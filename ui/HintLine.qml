import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The strip along the foot of the window (features/hint_line.feature): what
// the pointer rests on and the gestures it answers, as "SHIFT+CLICK
// lengthens", or a button's sentence; at the right, a held dial's value.
// While Shift, Ctrl or Alt is held the gestures that use exactly those keys
// are lit and the rest step back, so what a click will do is read before it
// is made. Resting, it points at the list of every key.
Rectangle {
    id: line
    objectName: "hintLine"
    // SETTINGS · WINDOW · HINT LINE. Off, it takes no room at all.
    property bool shown: true
    readonly property real stripHeight: 22

    // The modifiers held now, in the order a gesture names them.
    readonly property string held: [heldModifiers.ctrl ? "Ctrl" : "",
                                    heldModifiers.shift ? "Shift" : "",
                                    heldModifiers.alt ? "Alt" : ""].filter(name => name !== "").join("+")
    readonly property bool resting: Hints.title === "" && Hints.text === "" && Hints.gestures.length === 0

    // A gesture as the line writes it: its keys and action in capitals, then
    // what it does.
    function keysOf(gesture) {
        const mods = gesture.mods ? gesture.mods.split("+").map(modifierName).join("+") + "+" : ""
        return (mods + gesture.act).toUpperCase()
    }
    function modifierName(mod) {
        return mod === "Shift" ? qsTr("Shift") : mod === "Ctrl" ? qsTr("Ctrl") : mod === "Alt" ? qsTr("Alt") : mod
    }
    function lights(gesture) { return held !== "" && (gesture.mods || "") === held }

    // All the line says, as plain text: what a gate or a screen reader reads.
    readonly property string reading: resting ? restingText.text
        : Hints.text !== "" ? Hints.text
        : [Hints.title].concat(Hints.gestures.map(g => keysOf(g) + " " + g.says)).join("  ·  ")
    // Last resort only: more gestures than the width holds.
    readonly property bool cutShort: gestureRow.visible && gestureRow.implicitWidth > gestureRoom.width + 0.5

    implicitHeight: shown ? stripHeight : 0
    visible: shown
    color: Theme.transport
    Accessible.role: Accessible.StatusBar
    Accessible.name: reading

    Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: Theme.line }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12; anchors.rightMargin: 12
        spacing: 12

        Label {
            objectName: "hintTitle"
            visible: text !== ""
            text: Hints.text === "" ? Hints.title : ""
            color: Theme.ink; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1
        }
        Item {
            id: gestureRoom
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            Row {
                id: gestureRow
                anchors.verticalCenter: parent.verticalCenter
                visible: Hints.text === "" && !line.resting
                spacing: 16
                Repeater {
                    model: Hints.gestures
                    Row {
                        id: gesture
                        required property var modelData
                        required property int index
                        objectName: "hintGesture" + index
                        readonly property bool lit: line.lights(modelData)
                        readonly property string reading: keys.text + " " + says.text
                        spacing: 5
                        opacity: line.held === "" || lit ? 1.0 : 0.45
                        Label {
                            id: keys
                            text: line.keysOf(gesture.modelData)
                            color: gesture.lit ? Theme.acid : Theme.ink
                            font.pixelSize: 10; font.bold: true; font.letterSpacing: 0.5
                            anchors.baseline: says.baseline
                        }
                        Label {
                            id: says
                            text: gesture.modelData.says
                            color: gesture.lit ? Theme.acid : Theme.muted
                            font.pixelSize: 11
                        }
                    }
                }
            }
            // Fades the last gesture out where the width ends, rather than
            // cutting a word in half.
            Rectangle {
                visible: line.cutShort
                anchors.right: parent.right
                width: 24; height: parent.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "transparent" }
                    GradientStop { position: 1; color: line.color }
                }
            }
            Label {
                objectName: "hintSentence"
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, parent.width)
                visible: Hints.text !== ""
                text: Hints.text
                color: Theme.ink; font.pixelSize: 11
                elide: Text.ElideRight
            }
            Label {
                id: restingText
                objectName: "hintResting"
                anchors.verticalCenter: parent.verticalCenter
                visible: line.resting
                text: qsTr("Ctrl+/ lists every key")
                color: Theme.faint; font.pixelSize: 11
            }
        }
        Label {
            objectName: "hintValue"
            visible: text !== ""
            text: Hints.value
            color: Theme.ink; font.family: Theme.mono; font.pixelSize: 11; font.bold: true
        }
    }
}
