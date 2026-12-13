import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Format

// A labelled horizontal slider with a numeric readout — the inspector's
// workhorse for velocity, probability, micro-timing and lock value, and the
// mixer's for gain and pan. Named ValueDial because QtQuick.Controls already
// exports a Dial, and its Dial would win over a local file of the same name.
// The slider is a DialSlider, so it feels like every other dial; the readout
// takes a typed value on a double-click.
ColumnLayout {
    id: root
    property string label: ""
    property string readout: ""
    property real value: 0
    property real from: 0
    property real to: 1
    property color accent: Theme.acid
    property bool enabled: true
    // A height for the slider itself. Left at 0 the slider keeps its implicit
    // height; a dial that must take a press along its travel gives it one.
    property real grip: 0
    // Where a double-click puts it back (0 dB, centre), as one step of
    // history; left undefined, a double-click does nothing.
    property var defaultValue: undefined
    // How many of the readout's units make one of the dial's: 127 for a
    // velocity read in MIDI steps, 100 for a share read in percent, 1000 for
    // seconds read in ms. A typed number is taken in the readout's units, so
    // typing back what the readout says changes nothing.
    property real readoutScale: 1
    // Reads a typed value back as a number in the dial's own units. The
    // default takes "-6" and "-6 dB" alike, and "-inf" or "off" as the
    // bottom of the dial, where a fader reads so; a dial whose readout is not
    // a plain number (pan's "L20") brings its own, and one whose readout
    // cannot be typed back (a tracker-style lock) sets null. NaN means the
    // text was not a value.
    property var parseReadout: function(text) {
        return /^\s*(-?\s*(inf|∞)|off)/i.test(text) ? root.from : Format.typedNumber(text) / root.readoutScale
    }
    readonly property bool typeable: parseReadout !== null
    // Where the keyboard goes once a value is typed or let go: the window's
    // note entry, so Space and the note keys work again.
    property Item focusHome: ApplicationWindow.window ? ApplicationWindow.window.focusHome : null
    signal moved(real value)
    // The slider was taken hold of (true) or let go (false), after the
    // gesture that makes a drag one step of history was opened or closed.
    signal touched(bool held)
    spacing: 3

    function startTyping() {
        entry.text = readout
        entry.visible = true
        entry.forceActiveFocus()
        entry.selectAll()
    }
    // A typed value is applied as one step of history, held to the dial's
    // range like a drag; text that is not a value changes nothing.
    function applyTyped(text) {
        // The readout typed back as it stood is no edit: nothing is rounded
        // to what the readout shows, and no step of history is made.
        if (text.trim() === readout.trim()) return
        const typed = parseReadout(text)
        if (isNaN(typed)) return
        songModel.beginGesture()
        moved(Math.max(from, Math.min(to, typed)))
        songModel.endGesture()
    }
    // The keys go home afterwards, unless the field was let go by a click
    // into another text field: that field keeps them.
    function stopTyping() {
        if (!entry.visible) return
        const typingElsewhere = anotherFieldHasKeys()
        entry.visible = false
        if (focusHome && !typingElsewhere) focusHome.forceActiveFocus()
    }
    function anotherFieldHasKeys() {
        const item = Window.activeFocusItem
        return item !== null && item !== entry && item.cursorPosition !== undefined
    }

    RowLayout {
        Layout.fillWidth: true; spacing: 6
        Label { text: label; color: Theme.muted; font.pixelSize: 10; font.letterSpacing: 1 }
        Item { Layout.fillWidth: true }
        Label {
            id: readoutLabel
            objectName: root.objectName.length > 0 ? root.objectName + "Readout" : ""
            visible: !entry.visible
            text: readout; color: root.enabled ? Theme.ink : Theme.muted
            font.pixelSize: 11; font.family: Theme.mono; font.bold: true
            MouseArea {
                anchors.fill: parent
                enabled: root.enabled && root.typeable
                onDoubleClicked: root.startTyping()
            }
            // Said on the hint line beside the fader's own gestures; a
            // tooltip only with the line off.
            GestureHints {
                id: readoutHover
                enabled: root.enabled && root.typeable
                title: root.label !== "" ? root.label : qsTr("DIAL")
                gestures: [{ mods: "", act: Hints.doubleClick, says: qsTr("types a value") }]
            }
            ToolTip.visible: !Hints.lineShown && readoutHover.speaking
            ToolTip.delay: 900
            ToolTip.text: qsTr("Double-click to type a value")
        }
        // Stands in for the readout while a value is typed, in the same font
        // and place. Return applies it; Escape or a click elsewhere lets it go.
        TextField {
            id: entry
            objectName: root.objectName.length > 0 ? root.objectName + "Entry" : ""
            visible: false
            Layout.preferredWidth: Math.max(readoutLabel.implicitWidth + 12, 52)
            Layout.preferredHeight: readoutLabel.implicitHeight + 4
            padding: 2; leftPadding: 4; rightPadding: 4
            horizontalAlignment: Text.AlignRight
            color: Theme.ink; selectionColor: root.accent; selectedTextColor: Theme.onAccent
            font: readoutLabel.font
            background: Rectangle { color: Theme.bg; radius: 3; border.color: root.accent }
            onAccepted: {
                root.applyTyped(text)
                root.stopTyping()
            }
            Keys.onEscapePressed: root.stopTyping()
            onActiveFocusChanged: if (!activeFocus) root.stopTyping()
        }
    }
    DialSlider {
        // Named after its dial, so a gate can press the slider itself.
        objectName: root.objectName.length > 0 ? root.objectName + "Slider" : ""
        Layout.fillWidth: true
        Layout.preferredHeight: root.grip > 0 ? root.grip : -1
        Layout.minimumHeight: root.grip
        enabled: root.enabled
        accent: root.accent
        from: root.from; to: root.to; value: root.value
        defaultValue: root.defaultValue
        label: root.label
        readout: root.readout
        onAdjusted: function(v) { root.moved(v) }
        onTouched: function(held) { root.touched(held) }
    }
}
