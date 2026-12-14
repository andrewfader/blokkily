import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Every key the window answers, in one place (features/keys_sheet.feature):
// opened by Ctrl+/ or the ? beside HELP, closed by Escape, Return, a click
// outside it, or the same key again. A search at the top finds a key by its
// name or by what it does.
//
// Each row is { keys: what the sheet shows, sequences: the portable key
// sequences a window Shortcut answers for it, scoped: true for keys the note
// entry or a mode answers instead (the note keys, a track name's keys, the
// mouse), what: what it does }. bdd_window_layout holds the rows to the
// window's live Shortcuts both ways, and docs/usage.md's key table to the
// rows' keys, so none of the three can drift from the others.
Popup {
    id: sheet
    objectName: "keysSheet"
    modal: false
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    // Hung from the top rather than centred, so a search that shortens it
    // leaves the field where the eye is instead of moving it under the typing.
    x: Math.round((parent.width - width) / 2)
    y: 40
    width: Math.min(820, parent.width - 48)
    height: Math.min(sheetColumn.implicitHeight + 40, parent.height - 80)
    padding: 20
    background: Rectangle {
        color: Theme.panel; radius: 8
        border.color: Theme.line
    }

    // The window's own Ctrl+/ stands aside while a popup is open, so the
    // sheet answers it itself.
    Shortcut { sequence: "Ctrl+/"; enabled: sheet.opened; onActivated: sheet.close() }

    // A fresh search each time, with the keyboard, so the sheet is searched
    // by typing straight away; the window's typing guard keeps those letters
    // from writing notes.
    onOpened: {
        search.text = ""
        search.forceActiveFocus()
    }

    // The keys column holds the longest row of note keys on one line in the
    // font as this platform draws it, a little wider on some than others;
    // a row with more to say than that wraps.
    TextMetrics {
        id: longestNoteKeys
        font.family: Theme.mono; font.pixelSize: 11; font.bold: true
        text: "Q 2 W 3 E R 5 T 6 Y 7 U I"
    }
    readonly property real keysColumn: Math.max(170, Math.ceil(longestNoteKeys.advanceWidth) + 2)

    readonly property var groups: [
        { title: QT_TR_NOOP("TRANSPORT"), keys: [
            { keys: "Space", sequences: ["Space"], what: QT_TR_NOOP("Play or stop") },
            { keys: QT_TR_NOOP("Return or Home"), sequences: ["Return", "Home"],
              what: QT_TR_NOOP("Go to the start of the song") },
            { keys: "Ctrl+R", sequences: ["Ctrl+R"], what: QT_TR_NOOP("Record: arm and play; again to disarm") } ] },
        // The tracker's layout: the bottom two rows are one octave, the top
        // two the octave above, as Main.qml's note entry reads them.
        { title: QT_TR_NOOP("WRITING NOTES"), keys: [
            { keys: "Z S X D C V G B H N J M", sequences: [], scoped: true,
              what: QT_TR_NOOP("Write a note of the lower octave on the step, and move down") },
            { keys: "Q 2 W 3 E R 5 T 6 Y 7 U I", sequences: [], scoped: true,
              what: QT_TR_NOOP("Write a note of the upper octave on the step, and move down") },
            { keys: "Ctrl+← / →", sequences: ["Ctrl+Left", "Ctrl+Right"],
              what: QT_TR_NOOP("Move the octave the note keys write in") },
            { keys: "Tab / Shift+Tab", sequences: [], scoped: true,
              what: QT_TR_NOOP("Write on the next / previous track's channel") } ] },
        { title: QT_TR_NOOP("STEPS AND TRACKER"), keys: [
            { keys: QT_TR_NOOP("Arrow keys"), sequences: ["Left", "Right", "Up", "Down"],
              what: QT_TR_NOOP("Move the step cursor") },
            { keys: "Shift/Ctrl+↑↓", sequences: ["Shift+Up", "Shift+Down", "Ctrl+Up", "Ctrl+Down"],
              what: QT_TR_NOOP("Transpose the chosen notes, or the step, by a semitone / an octave") },
            { keys: QT_TR_NOOP("Backspace or Delete"), sequences: ["Backspace", "Delete"],
              what: QT_TR_NOOP("Remove the chosen clip or notes, or clear the row") },
            { keys: "Insert / Shift+Backspace", sequences: ["Insert", "Shift+Backspace"],
              what: QT_TR_NOOP("Push later rows down / pull them up") },
            { keys: "Alt+↑↓", sequences: ["Alt+Up", "Alt+Down"],
              what: QT_TR_NOOP("Make the chosen notes, or the step, a step longer / shorter") },
            { keys: "Alt+← / →", sequences: ["Alt+Left", "Alt+Right"],
              what: QT_TR_NOOP("Nudge the chosen notes or the step a tick, or move the chosen clip a bar") },
            { keys: "Ctrl+C / Ctrl+V", sequences: ["Ctrl+C", "Ctrl+V"],
              what: QT_TR_NOOP("Copy / paste what was chosen last: a clip, notes or the step") },
            { keys: "Ctrl+D", sequences: ["Ctrl+D"],
              what: QT_TR_NOOP("Repeat what was chosen last after itself: the step, the notes or the clip") },
            { keys: "Ctrl+1..0, Ctrl+Shift+1..6",
              sequences: ["Ctrl+1", "Ctrl+2", "Ctrl+3", "Ctrl+4", "Ctrl+5", "Ctrl+6", "Ctrl+7", "Ctrl+8",
                          "Ctrl+9", "Ctrl+0", "Ctrl+Shift+1", "Ctrl+Shift+2", "Ctrl+Shift+3",
                          "Ctrl+Shift+4", "Ctrl+Shift+5", "Ctrl+Shift+6"],
              what: QT_TR_NOOP("Toggle steps 1 to 16") } ] },
        { title: QT_TR_NOOP("CHOSEN NOTES"), keys: [
            { keys: "Ctrl+A / Ctrl+Shift+A", sequences: ["Ctrl+A", "Ctrl+Shift+A"],
              what: QT_TR_NOOP("Choose every note / the rest") },
            { keys: "Escape", sequences: ["Escape"],
              what: QT_TR_NOOP("Let go of the chosen clip or notes, or stop MIDI learn") } ] },
        // Ctrl+E and Ctrl+J are where other DAWs split and join, so those
        // hands work here too; Ctrl+L stays solo, so looping takes Shift.
        { title: QT_TR_NOOP("CLIPS"), keys: [
            { keys: "Ctrl+E", sequences: ["Ctrl+E"],
              what: QT_TR_NOOP("Split the chosen clip, or the one under the playhead, at the playhead") },
            { keys: "Ctrl+J", sequences: ["Ctrl+J"],
              what: QT_TR_NOOP("Join the chosen clip to the piece it continues or that continues it") },
            { keys: "Ctrl+Shift+L", sequences: ["Ctrl+Shift+L"],
              what: QT_TR_NOOP("Loop the chosen clip, or the playhead's bar; again to stop") } ] },
        // Solo is Ctrl+L because Ctrl+S is Save.
        { title: QT_TR_NOOP("TRACKS"), keys: [
            { keys: "Ctrl+T", sequences: ["Ctrl+T"], what: QT_TR_NOOP("New instrument track") },
            { keys: "Ctrl+M", sequences: ["Ctrl+M"], what: QT_TR_NOOP("Mute the selected track") },
            { keys: "Ctrl+L", sequences: ["Ctrl+L"], what: QT_TR_NOOP("Solo the selected track") } ] },
        // A click on a track's name hands it these keys until the next note
        // or press; M and S are note keys everywhere else.
        { title: QT_TR_NOOP("TRACK NAME"), note: QT_TR_NOOP("After a click on a track's name"), keys: [
            { keys: "M", sequences: [], scoped: true, what: QT_TR_NOOP("Mute that track") },
            { keys: "S", sequences: [], scoped: true, what: QT_TR_NOOP("Solo that track") },
            { keys: "A", sequences: [], scoped: true, what: QT_TR_NOOP("Arm that track to record") },
            { keys: "↑ / ↓", sequences: [], scoped: true,
              what: QT_TR_NOOP("Walk to the track above / below, keeping these keys") },
            { keys: "F2", sequences: [], scoped: true, what: QT_TR_NOOP("Rename that track") },
            { keys: "Escape", sequences: ["Escape"], what: QT_TR_NOOP("Give these keys back to the notes") } ] },
        { title: QT_TR_NOOP("VIEWS"), keys: [
            { keys: "Alt+1..9",
              sequences: ["Alt+1", "Alt+2", "Alt+3", "Alt+4", "Alt+5", "Alt+6", "Alt+7", "Alt+8", "Alt+9"],
              what: QT_TR_NOOP("1 everything, 2 step grid, 3 tracker, 4 piano roll, 5 score, 6 keyboards, 7 scene launcher, 8 versions, 9 song notes") },
            { keys: "Ctrl+,", sequences: ["Ctrl+,"], what: QT_TR_NOOP("SETTINGS; again to go back") } ] },
        { title: QT_TR_NOOP("MOUSE"), keys: [
            { keys: QT_TR_NOOP("Click or drag steps"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Paint them; from a lit step, clear them") },
            { keys: QT_TR_NOOP("Right-drag steps"), sequences: [], scoped: true, what: QT_TR_NOOP("Erase them") },
            { keys: QT_TR_NOOP("Shift-click a note"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Choose it in the piano roll, or let it go") },
            { keys: QT_TR_NOOP("Shift-click a key"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Choose every note of that pitch") },
            { keys: QT_TR_NOOP("Click an empty bar"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Place the open pattern on every track; Ctrl-click on one") },
            { keys: QT_TR_NOOP("Drag a clip"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Move it; with Ctrl, copy it") },
            { keys: QT_TR_NOOP("Double-click a name"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Rename the track or pattern") },
            { keys: QT_TR_NOOP("Right-click a name"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Open the track's or pattern's menu") } ] },
        // Every dial and fader takes hold the same way: the mixer's, the
        // sends, the inspector's and the click level.
        { title: QT_TR_NOOP("DIALS AND FADERS"), keys: [
            { keys: QT_TR_NOOP("Drag the handle"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Move it from where it is, without a jump") },
            { keys: QT_TR_NOOP("Shift-drag"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Move it finely, at a tenth; Shift may come and go mid-drag") },
            { keys: QT_TR_NOOP("Double-click"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Put it back to its default (0 dB, centre, send off)") },
            { keys: QT_TR_NOOP("Double-click a readout"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Type a value: Return applies it, Escape lets it go") } ] },
        { title: QT_TR_NOOP("FILE"), keys: [
            { keys: "Ctrl+S / Ctrl+Shift+S", sequences: ["Ctrl+S", "Ctrl+Shift+S"],
              what: QT_TR_NOOP("Save / save to a new file") },
            { keys: "Ctrl+N / Ctrl+O", sequences: ["Ctrl+N", "Ctrl+O"],
              what: QT_TR_NOOP("New session / open a project") },
            { keys: "Ctrl+Shift+N / Ctrl+Shift+O", sequences: ["Ctrl+Shift+N", "Ctrl+Shift+O"],
              what: QT_TR_NOOP("New window / open in a new window") },
            { keys: "Ctrl+Shift+R", sequences: ["Ctrl+Shift+R"],
              what: QT_TR_NOOP("Bounce the arrangement to disk (it was Ctrl+E, which now splits)") },
            { keys: "Ctrl+Z / Ctrl+Shift+Z or Ctrl+Y", sequences: ["Ctrl+Z", "Ctrl+Shift+Z", "Ctrl+Y"],
              what: QT_TR_NOOP("Undo / redo") },
            { keys: "Ctrl+H", sequences: ["Ctrl+H"], what: QT_TR_NOOP("Every step of history, branches too") } ] },
        { title: QT_TR_NOOP("WINDOW"), keys: [
            { keys: "Ctrl+[ / Ctrl+]", sequences: ["Ctrl+[", "Ctrl+]"],
              what: QT_TR_NOOP("Bring the left / right bar out, or send it back") },
            { keys: "Ctrl+F", sequences: ["Ctrl+F"], what: QT_TR_NOOP("Search the plugin browser") },
            { keys: "Ctrl+K", sequences: ["Ctrl+K"], what: QT_TR_NOOP("Ask the assistant") },
            { keys: QT_TR_NOOP("Escape in a field"), sequences: [], scoped: true,
              what: QT_TR_NOOP("Hand the keyboard back to the editors") },
            { keys: "F1", sequences: ["F1"], what: QT_TR_NOOP("Start the guided tour; during it, ask a question") },
            { keys: "Ctrl+/", sequences: ["Ctrl+/"], what: QT_TR_NOOP("Show or hide these keys") } ] }
    ]

    // What the search field holds, and the rows of a group it finds: by the
    // keys as shown or by what they do, in the language on screen.
    readonly property string query: search.text.trim().toLowerCase()
    function rowsMatching(rows, query) {
        if (query === "") return rows
        return rows.filter(row => qsTr(row.keys).toLowerCase().includes(query)
                                  || qsTr(row.what).toLowerCase().includes(query))
    }

    contentItem: Flickable {
        id: sheetScroll
        clip: true
        contentWidth: width
        contentHeight: sheetColumn.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        // Taller than the window, the sheet scrolls: the bar says there is
        // more below, so FILE and WINDOW are not lost under the fold.
        readonly property bool tallerThanView: contentHeight > height + 0.5
        ScrollBar.vertical: ScrollBar {
            objectName: "keysScroll"
            policy: sheetScroll.tallerThanView ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            width: 6
        }
        ColumnLayout {
            id: sheetColumn
            width: sheetScroll.width - (sheetScroll.tallerThanView ? 12 : 0)
            spacing: 14
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                SectionLabel { text: qsTr("KEYS"); color: Theme.acid }
                TextField {
                    id: search
                    objectName: "keysSearch"
                    Layout.fillWidth: true
                    Layout.maximumWidth: 320
                    placeholderText: qsTr("Find a key or what it does")
                    font.pixelSize: 12
                    selectByMouse: true
                    onAccepted: sheet.close()
                    Keys.onEscapePressed: sheet.close()
                }
                Item { Layout.fillWidth: true }
                Chip {
                    objectName: "closeKeysSheet"
                    text: "×"; implicitWidth: 24; implicitHeight: 22
                    accessibleLabel: qsTr("Close")
                    onClicked: sheet.close()
                }
            }
            Label {
                objectName: "keysNoMatch"
                visible: sheet.groups.every(group => sheet.rowsMatching(group.keys, sheet.query).length === 0)
                text: qsTr("No key does that")
                color: Theme.muted; font.pixelSize: 11
            }
            GridLayout {
                Layout.fillWidth: true
                columns: sheet.width > 600 ? 2 : 1
                columnSpacing: 28; rowSpacing: 14
                Repeater {
                    model: sheet.groups
                    ColumnLayout {
                        id: group
                        required property var modelData
                        readonly property var rows: sheet.rowsMatching(modelData.keys, sheet.query)
                        visible: rows.length > 0
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: 4
                        SectionLabel { text: qsTr(group.modelData.title) }
                        Label {
                            visible: group.modelData.note !== undefined
                            text: visible ? qsTr(group.modelData.note) : ""
                            color: Theme.muted; font.pixelSize: 10; font.italic: true
                        }
                        Repeater {
                            model: group.rows
                            RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 10
                                Label {
                                    objectName: "keysRowKeys"
                                    Layout.preferredWidth: sheet.keysColumn
                                    text: qsTr(modelData.keys)
                                    color: Theme.ink; font.family: Theme.mono
                                    font.pixelSize: 11; font.bold: true
                                    wrapMode: Text.Wrap
                                }
                                Label {
                                    objectName: "keysRowWhat"
                                    Layout.fillWidth: true; Layout.minimumWidth: 0
                                    text: qsTr(modelData.what)
                                    color: Theme.muted; font.pixelSize: 11
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
