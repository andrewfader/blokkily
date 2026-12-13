import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The bar across the top of the window: transport, tempo, undo and the
// view switcher.
ToolBar {
    id: root
    // The editors on screen, owned by the window; a chip asks for a change.
    property string view: "ALL"
    // The views a chip each, in the window's order (Alt+1..9 follows it).
    property var views: []
    // Where the keyboard goes back to once the tempo has been typed.
    property Item focusHome: null
    signal viewPicked(string name)
    // Every step of history, asked for by a right-click on UNDO.
    signal historyRequested()
    // Short of room, the bar gives up what is least needed first: the event
    // count, then the long labels, then the wordmark and the readouts'
    // captions. The controls themselves never run off the window's edge,
    // however narrow it is allowed to get (bdd_metronome sweeps the widths).
    // Each step is taken a little before the wider layout stops fitting.
    readonly property bool tight: width < 1480
    readonly property bool cramped: width < 1380
    readonly property bool narrow: width < 1280
    height: 52
    background: Rectangle {
        color: Theme.transport
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
        // Work going on behind the window (features/loading_progress.feature):
        // the plugin scan, filled as far as it has got, or audio being decoded
        // or warped, a block moving along. Drawn over the bar's bottom edge,
        // so it takes no room from the controls.
        Rectangle {
            id: activity
            objectName: "activityStrip"
            readonly property real scan: appController.scanProgress
            readonly property bool counted: scan >= 0
            readonly property bool busy: counted || appController.importsPending > 0
                                         || appController.warpRendersPending > 0
            anchors.bottom: parent.bottom
            width: parent.width; height: 3
            visible: busy
            color: Theme.raised
            clip: true
            Accessible.role: Accessible.ProgressBar
            Accessible.name: appController.status
            Rectangle {
                objectName: "activityFill"
                visible: activity.counted
                height: parent.height
                width: parent.width * Math.max(0, Math.min(1, activity.scan))
                color: Theme.blue
            }
            Rectangle {
                id: activitySweep
                visible: !activity.counted
                height: parent.height; width: parent.width / 5
                color: Theme.blue
                NumberAnimation on x {
                    running: activity.visible && !activity.counted
                    loops: Animation.Infinite
                    from: -activitySweep.width; to: activity.width
                    duration: 1400
                }
            }
        }
    }
    RowLayout {
        anchors.fill: parent; anchors.leftMargin: root.narrow ? 8 : 16
        anchors.rightMargin: root.narrow ? 8 : 16; spacing: root.narrow ? 3 : 7

        Label { text: "BLOKKILY"; color: Theme.acid; font.bold: true; font.letterSpacing: 2.5
            font.pixelSize: 15; visible: !root.narrow }

        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 22; color: Theme.line
            visible: !root.narrow }

        // Transport
        RowLayout {
            spacing: 4
            // The three transport buttons say what they do on the hint line,
            // as the chips do, and in a tooltip only with the line off.
            Rectangle {
                id: playButton
                objectName: "playButton"
                readonly property string hint: qsTr("Play / pause (Space)")
                GestureHints { sentence: playButton.hint }
                implicitWidth: 34; implicitHeight: 28; radius: 4
                color: transport.playing ? Theme.acid : Theme.raised
                border.color: transport.playing ? Theme.acid : Theme.line
                Label { anchors.centerIn: parent; text: transport.playing ? "||" : ">"
                    color: transport.playing ? Theme.onAccent : Theme.ink
                    font.family: Theme.mono; font.pixelSize: 14; font.bold: true }
                MouseArea { id: playMouse; anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    onClicked: appController.togglePlayback() }
                ToolTip.visible: !Hints.lineShown && playMouse.containsMouse; ToolTip.delay: 600
                ToolTip.text: hint
                Accessible.role: Accessible.Button
                Accessible.name: hint
                Accessible.onPressAction: appController.togglePlayback()
            }
            // Arms recording. While the song plays, what a MIDI keyboard
            // plays is written into the pattern under the playhead.
            Rectangle {
                id: recordButton
                objectName: "recordButton"
                readonly property string hint: qsTr("Record (Ctrl+R): arms and plays; again to disarm")
                GestureHints { sentence: recordButton.hint }
                property bool armed: appController.recordArmed
                implicitWidth: 30; implicitHeight: 28; radius: 4
                color: armed ? Theme.record : Theme.raised
                border.color: armed ? Theme.record : Theme.line
                Rectangle { anchors.centerIn: parent; width: 10; height: 10; radius: 5
                    color: parent.armed ? Theme.onAccent : Theme.record }
                MouseArea { id: recordMouse; anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    onClicked: appController.pressRecord() }
                ToolTip.visible: !Hints.lineShown && recordMouse.containsMouse; ToolTip.delay: 600
                ToolTip.text: hint
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Arm recording (Ctrl+R)")
                Accessible.onPressAction: appController.pressRecord()
            }
            Rectangle {
                id: rewindButton
                objectName: "rewindButton"
                readonly property string hint: qsTr("Back to the start (Home)")
                GestureHints { sentence: rewindButton.hint }
                implicitWidth: 30; implicitHeight: 28; radius: 4
                color: Theme.raised; border.color: Theme.line
                Label { anchors.centerIn: parent; text: "|<"; color: Theme.ink
                    font.family: Theme.mono; font.pixelSize: 12; font.bold: true }
                MouseArea { id: rewindMouse; anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    hoverEnabled: true
                    onClicked: appController.rewindPlayback() }
                ToolTip.visible: !Hints.lineShown && rewindMouse.containsMouse; ToolTip.delay: 600
                ToolTip.text: hint
                Accessible.role: Accessible.Button
                Accessible.name: hint
                Accessible.onPressAction: appController.rewindPlayback()
            }
        }

        // The click, the count-in and the click level (item 3.7).
        MetronomeControls { objectName: "metronomeControls" }

        Rectangle {
            Layout.preferredWidth: root.narrow ? 76 : 96; Layout.preferredHeight: 30; radius: 4
            color: Theme.raised; border.color: Theme.line
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 0
                Label { objectName: "positionReadout"; text: transport.position
                    color: transport.playing ? Theme.acid : Theme.ink
                    font.family: Theme.mono; font.pixelSize: 13; font.bold: true }
                Item { Layout.fillWidth: true }
                Label { text: qsTr("BAR"); color: Theme.muted; font.pixelSize: 8; font.letterSpacing: 1
                    visible: !root.narrow }
            }
        }

        // Tempo: dragged, scrolled, or typed. Dragging and the wheel move it
        // by whole beats per minute (a tenth with Shift held), and a
        // double-click takes a number from the keyboard.
        Rectangle {
            objectName: "tempoBox"
            Layout.preferredWidth: root.narrow ? 70 : 88; Layout.preferredHeight: 30; radius: 4
            color: Theme.raised; border.color: tempoField.visible ? Theme.acid : Theme.line
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 0
                Label { objectName: "tempoReadout"; visible: !tempoField.visible
                    text: transport.bpm.toFixed(2); color: Theme.ink
                    font.family: Theme.mono; font.pixelSize: 13; font.bold: true }
                TextField {
                    id: tempoField
                    objectName: "tempoField"
                    visible: false
                    Layout.fillWidth: true
                    padding: 0; background: Item {}
                    color: Theme.acid; font.family: Theme.mono; font.pixelSize: 13; font.bold: true
                    validator: DoubleValidator { bottom: 20; top: 300; decimals: 2 }
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    function finish() { visible = false; root.focusHome.forceActiveFocus() }
                    onAccepted: {
                        var typed = parseFloat(text)
                        if (!isNaN(typed)) appController.setTempo(typed)
                        finish()
                    }
                    onActiveFocusChanged: if (!activeFocus && visible) finish()
                    Keys.onEscapePressed: finish()
                }
                Item { Layout.fillWidth: true; visible: !tempoField.visible }
                Label { text: qsTr("BPM"); color: Theme.muted; font.pixelSize: 8; font.letterSpacing: 1
                    visible: !root.narrow }
            }
            MouseArea {
                anchors.fill: parent; cursorShape: Qt.SizeVerCursor
                visible: !tempoField.visible
                property real anchorY: 0
                property real anchorBpm: 120
                onPressed: function(mouse) { anchorY = mouse.y; anchorBpm = transport.bpm }
                onPositionChanged: function(mouse) {
                    var fine = mouse.modifiers & Qt.ShiftModifier
                    appController.setTempo(Math.round((anchorBpm + (anchorY - mouse.y)
                                            * (fine ? 0.1 : 0.5)) * 100) / 100)
                }
                onDoubleClicked: {
                    tempoField.text = transport.bpm.toFixed(2)
                    tempoField.visible = true
                    tempoField.forceActiveFocus()
                    tempoField.selectAll()
                }
                onWheel: function(wheel) {
                    var step = (wheel.modifiers & Qt.ShiftModifier) ? 0.1 : 1.0
                    var notches = wheel.angleDelta.y / 120
                    appController.setTempo(Math.round((transport.bpm + notches * step) * 100) / 100)
                }
            }
        }

        // The meter of the bar the playhead is in, read from the song's
        // meter map; a click offers that bar the other meters.
        Rectangle {
            objectName: "meterBox"
            Layout.preferredWidth: 58; Layout.preferredHeight: 30; radius: 4
            color: meterMouse.containsMouse ? Theme.raised : "transparent"
            border.color: Theme.line
            Label {
                objectName: "meterReadout"
                anchors.centerIn: parent
                text: transport.meter.replace("/", " / ")
                color: Theme.ink; font.family: Theme.mono; font.pixelSize: 12; font.bold: true
            }
            MouseArea {
                id: meterMouse
                anchors.fill: parent; hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    transportMeterMenu.bar = transport.bar
                    transportMeterMenu.popup(parent, 0, parent.height)
                }
            }
            MeterMenu { id: transportMeterMenu; objectName: "transportMeterMenu" }
        }

        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 22; color: Theme.line }
        // The history chips sit as tight as the view chips do, so CLEAR
        // takes no room the bar's other controls need.
        RowLayout {
            objectName: "historyChips"
            spacing: 2
            TextMetrics { id: historyName; text: qsTr("CLEAR", "empty the whole song")
                font.pixelSize: 11; font.bold: true; font.letterSpacing: 1 }
            // As wide as the widest of the three labels, whatever the language.
            readonly property real chipWidth: Math.ceil(Math.max(historyName.advanceWidth, undoChip.labelWidth,
                                                                 redoChip.labelWidth)) + 12
            // Each says which step it would take, so an undo is never blind.
            Chip { id: undoChip; objectName: "undoButton"; text: qsTr("UNDO"); idle: !songModel.canUndo
                   hint: songModel.undoLabel !== ""
                         ? qsTr("Undo · %1 (Ctrl+Z). Right-click: every step (Ctrl+H)").arg(songModel.undoLabel)
                         : qsTr("Nothing to undo")
                   labelPadding: 10; implicitWidth: parent.chipWidth
                   onClicked: appController.undo()
                   onRightClicked: root.historyRequested() }
            Chip { id: redoChip; objectName: "redoButton"; text: qsTr("REDO"); idle: !songModel.canRedo
                   hint: songModel.redoLabel !== "" ? qsTr("Redo · %1 (Ctrl+Shift+Z)").arg(songModel.redoLabel)
                                                    : qsTr("Nothing to redo")
                   labelPadding: 10; implicitWidth: parent.chipWidth
                   onClicked: appController.redo() }
            // Empties the song so the producer can start from nothing; it is one
            // step of history, so the UNDO beside it brings everything back.
            Chip { objectName: "clearButton"; hint: qsTr("Clear the whole song. UNDO brings it back"); text: qsTr("CLEAR", "empty the whole song"); accent: Theme.record
                   labelPadding: 10; implicitWidth: parent.chipWidth
                   accessibleLabel: "Clear everything"
                   onClicked: appController.clearEverything() }
        }

        Item { Layout.fillWidth: true }

        // View switcher — these actually switch the editors. Six views share
        // the bar with everything else, so the chips sit tighter than a
        // chip's usual padding.
        RowLayout {
            objectName: "viewSwitcher"
            spacing: 2
            Repeater {
                model: root.views
                Chip {
                    required property var modelData
                    required property int index
                    objectName: "view" + modelData
                    readonly property var names: ({
                        "ALL": qsTr("ALL"), "STEP": qsTr("STEP"), "TRACKER": qsTr("TRACKER"),
                        "PIANO": qsTr("PIANO"), "SCORE": qsTr("SCORE"), "KEYS": qsTr("KEYS"),
                        "LAUNCH": qsTr("LAUNCH"), "VERSIONS": qsTr("VERSIONS"), "NOTES": qsTr("NOTES")
                    })
                    readonly property var shortNames: ({
                        "ALL": qsTr("ALL", "short view tab"), "STEP": qsTr("STEP", "short view tab"), "TRACKER": qsTr("TRK", "short view tab"), "PIANO": qsTr("ROLL", "short view tab"),
                        "SCORE": qsTr("SCORE", "short view tab"), "KEYS": qsTr("KEYS", "short view tab"), "LAUNCH": qsTr("LNCH", "short view tab"),
                        "VERSIONS": qsTr("VERS", "short view tab"), "NOTES": qsTr("NOTE", "short view tab")
                    })
                    readonly property var shortestNames: ({
                        "ALL": qsTr("ALL", "short view tab"), "STEP": qsTr("STP", "short view tab"), "TRACKER": qsTr("TRK", "short view tab"), "PIANO": qsTr("ROL", "short view tab"),
                        "SCORE": qsTr("SCR", "short view tab"), "KEYS": qsTr("KEY", "short view tab"), "LAUNCH": qsTr("LNC", "short view tab"),
                        "VERSIONS": qsTr("VER", "short view tab"), "NOTES": qsTr("NTS", "short view tab")
                    })
                    // What the view is, in full, for a chip that may read LNCH.
                    readonly property var fullNames: ({
                        "ALL": qsTr("Everything at once"), "STEP": qsTr("Step grid"), "TRACKER": qsTr("Tracker"),
                        "PIANO": qsTr("Piano roll"), "SCORE": qsTr("Score"), "KEYS": qsTr("Playable keyboards"),
                        "LAUNCH": qsTr("Scene launcher"), "VERSIONS": qsTr("Saved versions"), "NOTES": qsTr("Song notes")
                    })
                    hint: qsTr("%1 (Alt+%2)").arg(fullNames[modelData]).arg(index + 1)
                    readonly property string shown: root.narrow ? shortestNames[modelData]
                                                  : root.cramped ? shortNames[modelData] : names[modelData]
                    text: shown
                    accessibleLabel: modelData
                    labelPadding: root.narrow ? 3 : root.tight ? 8 : 12
                    implicitWidth: Math.ceil(viewName.advanceWidth) + labelPadding + 1
                    TextMetrics {
                        id: viewName
                        text: shown
                        font.pixelSize: 11; font.bold: true; font.letterSpacing: 1
                    }
                    on: root.view === modelData
                    onClicked: root.viewPicked(modelData)
                }
            }
        }

        Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 22; color: Theme.line }

        // The least needed readout on the bar: it elides first when the bar is
        // short of room, so the controls after it never run off the window.
        Label {
            id: eventCount
            objectName: "eventCount"
            readonly property string full: patternModel.eventCount + " EVENTS"
            TextMetrics { id: eventCountFull; font: eventCount.font; text: eventCount.full }
            // Short of room it keeps the number and drops the word.
            text: width + 0.5 >= eventCountFull.advanceWidth ? full : patternModel.eventCount
            color: Theme.muted; font.pixelSize: 11
            elide: Text.ElideRight
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.maximumWidth: eventCountFull.advanceWidth
            visible: !root.tight
        }
        Chip { objectName: "rescanButton"
               text: appController.scanning ? (root.narrow ? "…" : qsTr("SCANNING…"))
                     : root.narrow ? qsTr("SCAN") : root.tight ? qsTr("RESCAN") : qsTr("RESCAN PLUGINS")
               accessibleLabel: "Rescan plugins"
               onClicked: appController.rescanPlugins() }
    }
}
