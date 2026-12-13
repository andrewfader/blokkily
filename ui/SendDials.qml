import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A track's sends, one per return bus. A send is post-fader and pre-pan
// unless PRE takes it before the fader. Levels are mixer moves: they reach the
// running engine without a rebuild.
ColumnLayout {
    id: root
    required property int trackIndex
    spacing: 2

    // One row per return: the rows follow the song's structure, their values
    // follow the mix (songModel.sendLevels), so dragging a send never has its
    // row rebuilt under the pointer.
    Repeater {
        model: songModel.returns.length
        ColumnLayout {
            id: send
            required property int index
            readonly property var modelData: {
                const rows = songModel.sendLevels[root.trackIndex]
                return rows !== undefined && rows[index] !== undefined
                       ? rows[index]
                       : ({bus: index, letter: "", levelDb: -60, levelText: qsTr("off"),
                           pre: false, active: false})
            }
            Layout.fillWidth: true; spacing: 1
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                Label { text: qsTr("SEND ") + send.modelData.letter; color: Theme.muted
                    font.pixelSize: 10; font.letterSpacing: 1 }
                Item { Layout.fillWidth: true }
                // The slider's own readout, so the hint line reads the same.
                Label {
                    objectName: "sendReadout" + root.trackIndex + "_" + send.modelData.bus
                    text: sendLevel.readout
                    color: Theme.ink; font.pixelSize: 11; font.family: Theme.mono; font.bold: true
                }
                Chip {
                    objectName: "sendPre" + root.trackIndex + "_" + send.modelData.bus
                    text: qsTr("PRE"); implicitHeight: 18; accent: Theme.amber
                    on: send.modelData.pre
                    onClicked: songModel.setSendPreFader(root.trackIndex, send.modelData.bus,
                                                         !send.modelData.pre)
                }
            }
            // The slider has a height of its own, so it can be pressed and
            // dragged anywhere along its travel. Its bottom is off, and so is
            // what a double-click puts back.
            DialSlider {
                id: sendLevel
                objectName: "send" + root.trackIndex + "_" + send.modelData.bus
                Layout.fillWidth: true
                Layout.preferredHeight: 18; Layout.minimumHeight: 18
                from: -60; to: 6
                defaultValue: -96
                value: send.modelData.levelDb
                accent: Theme.amber
                lit: send.modelData.active
                label: qsTr("SEND ") + send.modelData.letter
                // At the bottom of its travel a send is off, and says so the
                // same way whether it was never turned up or was reset.
                readout: send.modelData.levelDb <= -59.95 ? qsTr("off") : send.modelData.levelText
                onAdjusted: function(v) {
                    songModel.setSendLevel(root.trackIndex, send.modelData.bus, v <= -59.95 ? -96 : v)
                }
            }
        }
    }
}
