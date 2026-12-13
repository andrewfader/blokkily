import QtQuick
import QtQuick.Controls

// A toggle or a push button: lit in its accent colour while it is on.
Rectangle {
    id: chip
    property alias text: chipText.text
    property bool on: false
    property color accent: Theme.acid
    property string accessibleLabel: ""
    // Nothing to do just now (UNDO at the start of history): dimmed and deaf
    // to a left click, yet unlike a disabled chip it still says why when the
    // pointer rests on it, and a right-click still reaches its menu.
    property bool idle: false
    // Said on the hint line (a tooltip, with the line off) when the pointer
    // rests on the chip: what it does, its key, and any gesture beyond a
    // click. Without one, a label that says more than the chip's text does.
    property string hint: ""
    readonly property string tip: hint !== "" ? hint
                                  : accessibleLabel !== "" && accessibleLabel.toUpperCase() !== text.toUpperCase()
                                    ? accessibleLabel : chipText.truncated ? text : ""
    // The room left either side of the label. A chip sized to its text with
    // less padding than the usual says so, or its label is elided.
    property real labelPadding: 12
    // The width the label wants, for a chip that sets its own width but
    // must still fit a longer label (a translation).
    readonly property real labelWidth: chipText.implicitWidth
    signal clicked()
    signal rightClicked()
    signal doubleClicked()
    implicitWidth: Math.max(28, chipText.implicitWidth + 22)
    implicitHeight: 26
    opacity: enabled && !idle ? 1.0 : 0.4
    radius: 4
    color: chipMouse.pressed && !idle ? (on ? Qt.darker(accent, 1.2) : Theme.line)
         : on ? accent : (chipMouse.containsMouse && !idle ? Theme.raised : "transparent")
    border.color: on ? accent : activeFocus ? Theme.acid : Theme.line
    Behavior on color { ColorAnimation { duration: 90 } }
    Behavior on border.color { ColorAnimation { duration: 90 } }
    // Said on the hint line while the pointer rests here; a tooltip only
    // when the line is turned off.
    readonly property bool tipShowing: tip !== "" && !Hints.lineShown
                                       && chipMouse.containsMouse && !chipMouse.pressed
    ToolTip.visible: tipShowing
    ToolTip.delay: 600
    ToolTip.text: tip
    Accessible.role: Accessible.Button
    Accessible.name: accessibleLabel !== "" ? accessibleLabel : text
    Accessible.description: hint
    Accessible.onPressAction: if (!idle) clicked()
    Keys.onSpacePressed: if (!idle) clicked()
    Keys.onReturnPressed: if (!idle) clicked()
    Label {
        id: chipText; anchors.centerIn: parent
        // The chip sets its own size; the label has the same bounds so an
        // overflowing name (a producer has not renamed) trims to "WRPED...".
        width: parent.width - labelPadding
        color: parent.on ? Theme.onAccent : Theme.ink
        font.pixelSize: 11; font.bold: true; font.letterSpacing: 1
        elide: Text.ElideRight
        Accessible.ignored: true
    }
    function reportTip() {
        if (chipMouse.containsMouse && tip !== "") Hints.say(chip, tip)
        else Hints.clear(chip)
    }
    onTipChanged: reportTip()
    Component.onDestruction: Hints.clear(chip)
    MouseArea {
        id: chipMouse; anchors.fill: parent; hoverEnabled: true
        onContainsMouseChanged: chip.reportTip()
        cursorShape: idle ? Qt.ArrowCursor : Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: function(mouse) {
            if (mouse.button === Qt.RightButton) parent.rightClicked()
            else if (!parent.idle) parent.clicked()
        }
        onDoubleClicked: function(mouse) {
            if (mouse.button === Qt.LeftButton) parent.doubleClicked()
        }
    }
}
