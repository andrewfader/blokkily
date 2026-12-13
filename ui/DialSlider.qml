import QtQuick
import QtQuick.Controls

// One feel for every dial and fader in the window: the mixer's gain, pan and
// sends, the return faders, the inspector's dials and the click level.
//
// - A press on the handle takes hold of it where it is: grabbing a fader to
//   nudge it never leaps the mix mid-playback.
// - A press on the travel away from the handle jumps there, then drags on
//   from that point.
// - Shift fines the drag down to a tenth, and with Shift a press never jumps.
//   Shift may come and go mid-drag; the value carries on from where it is.
// - A double-click puts the default back, as one step of history with
//   whatever its first click did. A quick second grab after a drag is not
//   one.
// - One drag is one step of history.
//
// The value is the caller's to keep: the slider shows `value` and asks for a
// new one through adjusted(), so the song model stays the only copy.
Slider {
    id: dial

    // Where a double-click puts it back (0 dB, centre, send off). Left
    // undefined, a double-click does nothing.
    property var defaultValue: undefined
    property color accent: Theme.acid
    // Drawn in its accent while lit (a send that feeds something, a click
    // that is on); greyed otherwise.
    property bool lit: enabled
    property real handleSize: 12
    property real grooveThickness: 4
    // What the dial is (GAIN, SEND A), named on the hint line.
    property string label: ""
    // Said first in the tooltip, above how to drag, when the hint line is
    // off; while held, a dial with a hint shows it at once, so a level reads
    // under the pointer.
    property string hint: ""
    // The value in the words the strip shows it ("-6.2 dB"): the hint line
    // reads it while the dial is held, so the two always match.
    property string readout: ""
    // True while the pointer holds the dial.
    readonly property bool held: grip.pressed

    // The producer asked for this value, by dragging, pressing the travel or
    // double-clicking.
    signal adjusted(real value)
    // The dial was taken hold of (true) or let go (false), after the gesture
    // that makes a drag one step of history was opened or closed.
    signal touched(bool held)

    // A slider keeps no keyboard focus, so the arrow keys and Space stay with
    // the editors after a fader has been dragged.
    focusPolicy: Qt.NoFocus

    // How far the handle's centre can travel, in pixels: a drag that long
    // spans the whole range, so the handle stays under the pointer.
    readonly property real travel: Math.max(1, availableWidth - handle.width)
    // How close to the handle's centre a press still takes hold of it: its
    // half-width and 4 px either side, so a small handle is easy to catch.
    readonly property real handleReach: handle.width / 2 + 4

    function clamped(v) { return Math.max(from, Math.min(to, v)) }
    function snapped(v) { return stepSize > 0 ? from + Math.round((v - from) / stepSize) * stepSize : v }
    function onHandle(x) { return Math.abs(x - (handle.x + handle.width / 2)) <= handleReach }
    // The value the travel stands for at x, as the stock slider jumps to it.
    function valueAt(x) {
        const position = (x - leftPadding - handle.width / 2) / travel
        return clamped(snapped(from + position * (to - from)))
    }

    // The gestures every dial answers, for the hint line.
    readonly property var gestures: {
        const all = [{ mods: "", act: Hints.drag, says: qsTr("sets") },
                     { mods: "Shift", act: Hints.drag, says: qsTr("fine") }]
        if (defaultValue !== undefined) all.push({ mods: "", act: Hints.doubleClick, says: qsTr("resets") })
        return all
    }
    // While held, the line keeps the dial's words and value even when the
    // pointer has wandered off it, until the dial is let go. The value goes
    // with the hold: let go under the pointer, the line reads its gestures
    // alone again.
    function reportHint() {
        if (!(hover.hovered && dial.visible) && !held) {
            Hints.clear(dial)
            return
        }
        Hints.show(dial, label !== "" ? label : qsTr("DIAL"), gestures)
        Hints.showValue(dial, held ? readout : "")
    }
    onHeldChanged: reportHint()
    onVisibleChanged: reportHint()
    onReadoutChanged: if (held) Hints.showValue(dial, readout)
    Component.onDestruction: Hints.clear(dial)

    HoverHandler { id: hover; onHoveredChanged: dial.reportHint() }
    ToolTip.visible: !Hints.lineShown && (hover.hovered || (held && hint !== ""))
    ToolTip.delay: held ? 0 : 900
    ToolTip.text: {
        const howTo = defaultValue !== undefined ? qsTr("Double-click to reset · Shift-drag for fine")
                                                  : qsTr("Shift-drag for fine")
        return hint !== "" ? hint + "\n" + howTo : howTo
    }

    background: Rectangle {
        x: dial.leftPadding
        y: dial.topPadding + dial.availableHeight / 2 - height / 2
        width: dial.availableWidth; height: dial.grooveThickness; radius: height / 2
        color: Theme.line
        Rectangle {
            width: parent.width * dial.visualPosition; height: parent.height
            radius: parent.radius; color: dial.lit ? dial.accent : Theme.muted
        }
    }
    handle: Rectangle {
        x: dial.leftPadding + dial.visualPosition * (dial.availableWidth - width)
        y: dial.topPadding + dial.availableHeight / 2 - height / 2
        width: dial.handleSize; height: dial.handleSize; radius: width / 2
        color: dial.lit ? dial.accent : Theme.muted
        border.color: Theme.onAccent; border.width: 2
    }

    // The pointer is handled here rather than by the stock slider, which
    // jumps to every press and has no fine mode.
    MouseArea {
        id: grip
        anchors.fill: parent
        z: 1
        // A drag that wanders off the dial, over a scrolling mixer, stays
        // the dial's.
        preventStealing: true

        // The drag runs relative to an anchor: the pointer's x and the
        // dial's value when it was last taken hold of, or when Shift changed.
        property real anchorX: 0
        property real anchorValue: 0
        property real lastValue: 0
        property bool fine: false

        // A double-click's release puts the default back, in the same step
        // of history as its second press. Qt's own double-click is used, not
        // the time between presses: a drag let go and a quick grab elsewhere
        // is not a double-click, and must not reset the fader.
        property bool doubled: false
        // Whether this hold has dragged the value, and whether the hold
        // before it did: two quick nudges are two drags, not a double-click.
        property bool dragged: false
        property bool draggedBefore: false

        function shifted(mouse) { return (mouse.modifiers & Qt.ShiftModifier) !== 0 }
        function anchorAt(x, value) { anchorX = x; anchorValue = value; lastValue = value }
        function letGo() {
            if (doubled && dial.value !== dial.defaultValue) dial.adjusted(dial.defaultValue)
            doubled = false
            songModel.endGesture()
            dial.touched(false)
        }

        onPressed: function(mouse) {
            songModel.beginGesture()
            dial.touched(true)
            draggedBefore = dragged
            dragged = false
            fine = shifted(mouse)
            const grabbed = fine || dial.onHandle(mouse.x)
            const start = grabbed ? dial.value : dial.valueAt(mouse.x)
            if (start !== dial.value) dial.adjusted(start)
            anchorAt(mouse.x, start)
        }
        onPositionChanged: function(mouse) {
            if (shifted(mouse) !== fine) {
                fine = !fine
                anchorAt(mouse.x, lastValue)
            }
            const rate = fine ? 0.1 : 1
            const moved = (mouse.x - anchorX) / dial.travel * (dial.to - dial.from) * rate
            const value = dial.clamped(dial.snapped(anchorValue + moved))
            if (value === lastValue) return
            dragged = true
            lastValue = value
            dial.adjusted(value)
        }
        onDoubleClicked: {
            doubled = dial.defaultValue !== undefined && !draggedBefore
            // The first click may have jumped the value along the travel;
            // the reset takes that back in the same step.
            if (doubled) songModel.continueLastGesture()
        }
        onReleased: letGo()
        // A hold taken away (a popup opening over it) resets nothing.
        onCanceled: {
            doubled = false
            letGo()
        }
    }
}
