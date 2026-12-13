import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Format

// The three projections of the canonical pattern that are edited step by
// step: the step grid, the tracker and the piano roll. Each one writes
// through the same pattern model, and a note typed or drawn in any of them
// updates that shared pattern; the roll addresses individual chord voices.
// The step grid and the tracker/roll row are panels of a dock of their own
// (features/window_layout.feature): each has a grip to move it above or
// below the other, and the step grid has a gap under it that sizes it.
Item {
    id: root
    // Which editors the window is showing: ALL, STEP, TRACKER, PIANO, KEYS or
    // LAUNCH (the scene launcher, which shows none of them).
    property string view: "ALL"
    readonly property real playStep: appController.patternPlayStep
    readonly property int playRow: playStep < 0 ? -1 : Math.floor(playStep)
    // Each step cell and tracker row reads only its own step (stepRow), and
    // reads it again when the pattern's revision moves: a pattern of any
    // length then costs the rows on screen, where reading patternModel.steps
    // converted every step of it for every cell.
    function stepRow(step) { return patternModel.stepRow(step) }

    // The octave new notes land in, owned by the window.
    property int entryOctave: 3
    readonly property int entryBase: (entryOctave + 1) * 12
    readonly property bool showTracker: view === "ALL" || view === "TRACKER"
    readonly property bool showRoll: view === "ALL" || view === "PIANO"
    readonly property bool showScore: view === "SCORE"
    // Where the keyboard goes back to after a click in an editor.
    property Item focusHome: null
    required property var pickTrack
    // The order of the grid and the tracker/roll row, and the grid's height
    // (0: what it wants): the window's settings, picked here.
    property var editorOrder: []
    property real gridHeight: 0
    signal editorOrderPicked(var order)
    signal gridHeightPicked(real height)
    // The track list's height in the step grid (0: all its rows).
    property real stemRackHeight: 0
    signal stemRackHeightPicked(real height)
    QtObject {
        id: rackSizing
        property bool active: false
        property real height: 0
        property real height0: 0
    }
    // A pitch written onto a step: the window writes and sounds it.
    signal noteWritten(int step, int key)
    signal octavePicked(int octave)
    // Laid out as the grid and the tracker/roll split always were: the one
    // that fills is the one the view focuses, and in KEYS neither is shown.
    Layout.fillWidth: true; Layout.fillHeight: true
    objectName: "stepEditors"
    // What a stroke over the step grid or the track list does, for the hint
    // line: the press decides it (StepPaintArea.qml).
    readonly property var paintGestures: [
        { mods: "", act: Hints.drag, says: qsTr("paints") },
        { mods: "", act: Hints.rightClick, says: qsTr("erases") },
        { mods: "Shift", act: Hints.click, says: qsTr("puts cursor") },
        { mods: "Ctrl", act: Hints.click, says: qsTr("plays from") }]
    visible: view !== "KEYS" && view !== "LAUNCH" && view !== "VERSIONS" && view !== "NOTES"
             && view !== "SETTINGS"
    implicitHeight: editorStack.implicitHeight
    implicitWidth: editorStack.implicitWidth

    // Over the stack: each area's grip and the gap under the step grid.
    PanelDock {
        id: editorDock
        objectName: "stepEditorDock"
        anchors.fill: editorStack
        z: 5
        rowBase: 0
        spacing: editorStack.rowSpacing
        gripOffsetY: 26
        shippedOrder: ["grid", "split"]
        order: root.editorOrder
        heights: ({ "grid": root.gridHeight })
        panels: ({ "grid": gridSection, "split": editorSplit })
        resizable: ["grid"]
        onOrderPicked: order => root.editorOrderPicked(order)
        onHeightPicked: (key, height) => root.gridHeightPicked(height)
    }

    GridLayout {
    id: editorStack
    anchors.fill: parent
    columns: 1
    rowSpacing: 10; columnSpacing: 0

    // ------------------------------------------------------ step grid
    ColumnLayout {
        id: gridSection
        objectName: "gridSection"
        Layout.row: editorDock.rowOf("grid")
        Layout.fillWidth: true
        Layout.fillHeight: root.view === "STEP"
        // The detailed grid's 104, plus a row of the stem rack per track,
        // unless the gap under it was dragged to another height.
        readonly property real wantedHeight: 104 + stemRackBox.shownHeight + spacing
            + (stemRackSizer.visible ? stemRackSizer.Layout.preferredHeight + spacing : 0)
        readonly property real pickedHeight: editorDock.heightOf("grid")
        Layout.preferredHeight: pickedHeight > 0 ? pickedHeight : wantedHeight
        Layout.maximumHeight: root.view === "STEP" || pickedHeight > 0 ? 100000 : wantedHeight
        spacing: 5
        visible: root.view === "ALL" || root.view === "STEP"
        RowLayout {
            Layout.fillWidth: true
            SectionLabel { text: qsTr("STEP GRID") }
            // On, the editors open whatever the selected track is playing,
            // so all three move with the song; off, they stay put.
            Chip {
                objectName: "followButton"
                text: qsTr("FOLLOW"); implicitHeight: 18
                on: appController.followPlayback
                accessibleLabel: "Follow the song while it plays"
                onClicked: appController.setFollowPlayback(!appController.followPlayback)
            }
            Item { Layout.fillWidth: true }
        }
        // The stem rack: every stem's part of the open pattern, one row each,
        // as a channel rack shows it. The name picks the stem the editors
        // below show; a stroke along a row paints that stem's own part.
        // The rack's own box: as tall as its rows, unless the edge under it
        // was dragged to another height; shorter than its rows, it scrolls.
        Flickable {
            id: stemRackBox
            objectName: "stemRackBox"
            GestureHints { title: qsTr("TRACK LIST"); gestures: root.paintGestures }
            Layout.fillWidth: true
            Layout.fillHeight: false
            // Every row at 16 px, and at the most each takes (48).
            readonly property int rows: Math.max(1, patternModel.trackerHeads.length)
            readonly property real naturalHeight: rows * 16 + (rows - 1) * 3
            readonly property real mostHeight: naturalHeight + rows * (48 - 16)
            readonly property real picked: rackSizing.active ? rackSizing.height : root.stemRackHeight
            // One row at least. Taller than every row, the rows share the
            // room; shorter, they keep 16 px and scroll.
            readonly property real shownHeight: picked > 0
                ? Math.max(16, Math.min(mostHeight, picked)) : naturalHeight
            readonly property real rowHeight: shownHeight > naturalHeight
                ? 16 + (shownHeight - naturalHeight) / rows : 16
            Layout.preferredHeight: shownHeight
            Layout.maximumHeight: shownHeight
            Layout.minimumHeight: shownHeight
            contentWidth: width
            contentHeight: stemRack.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height + 0.5
            ScrollBar.vertical: ScrollBar {
                objectName: "stemRackScroll"
                policy: stemRackBox.interactive ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            }
        ColumnLayout {
            id: stemRack
            objectName: "stemRack"
            width: stemRackBox.width - (stemRackBox.interactive ? 10 : 0)
            spacing: 3
            // The step columns every row shares: they start after the names
            // and scroll with the grid below, so the same stretch of the
            // pattern shows in both.
            readonly property real nameWidth: 72
            readonly property real stepsX: nameWidth + spacing
            readonly property real stepsWidth: Math.max(0, width - stepsX)
            readonly property int count: patternModel.stepCount
            readonly property real gap: 3
            readonly property real stride:
                Math.max(12 + gap, (stepsWidth + gap) / Math.max(1, count))
            readonly property real maxScroll: Math.max(0, count * stride - gap - stepsWidth)
            readonly property real scrollX: stepGrid.maxScroll > 0
                ? stepGrid.scrollX / stepGrid.maxScroll * maxScroll : 0
            readonly property int built:
                Math.min(count, Math.ceil(stepsWidth / stride) + 1 + 2 * 64)
            readonly property int first: Math.max(0, Math.min(count - built,
                Math.floor(scrollX / stride) - 64))
            Repeater {
                model: patternModel.trackerHeads
                RowLayout {
                    id: rackRow
                    required property var modelData
                    required property int index
                    objectName: "stemRow" + index
                    Layout.fillWidth: true
                    Layout.fillHeight: false
                    Layout.preferredHeight: stemRackBox.rowHeight
                    Layout.maximumHeight: stemRackBox.rowHeight
                    spacing: stemRack.spacing
                    Rectangle {
                        objectName: "stemName" + rackRow.index
                        GestureHints {
                            title: qsTr("TRACK")
                            gestures: [{ mods: "", act: Hints.click, says: qsTr("selects") },
                                       { mods: "", act: Hints.rightClick, says: qsTr("menu") }]
                        }
                        Layout.preferredWidth: stemRack.nameWidth; Layout.fillHeight: true
                        radius: 3
                        color: rackRow.modelData.selected ? Theme.raised : "transparent"
                        border.color: rackRow.modelData.selected ? Theme.acid : Theme.line
                        Label {
                            anchors.fill: parent; anchors.leftMargin: 5; anchors.rightMargin: 3
                            verticalAlignment: Text.AlignVCenter
                            text: (rackRow.modelData.selected ? "▸ " : "") + rackRow.modelData.name
                            color: rackRow.modelData.selected ? Theme.acid : Theme.ink
                            font.pixelSize: 9; font.bold: true; elide: Text.ElideRight
                        }
                        TrackNameMouseArea {
                            track: rackRow.modelData.track
                            pickTrack: root.pickTrack
                        }
                    }
                    Item {
                        id: rackSteps
                        Layout.fillWidth: true; Layout.fillHeight: true
                        clip: true
                        Repeater {
                            model: stemRack.built
                            Rectangle {
                                required property int index
                                readonly property int step: stemRack.first + index
                                readonly property bool on: patternModel.revision,
                                    patternModel.stemStep(rackRow.modelData.track, step)
                                objectName: "stemStep" + rackRow.index + "-" + step
                                x: step * stemRack.stride - stemRack.scrollX
                                width: stemRack.stride - stemRack.gap
                                height: rackSteps.height
                                radius: 2
                                color: on ? (rackRow.modelData.selected ? Theme.acid : Theme.blue)
                                          : (step % 4 === 0 ? Theme.raised : Theme.panel)
                                border.color: root.playRow === step ? Theme.ink : Theme.line
                            }
                        }
                    }
                }
            }
        }
        // One stroke area over every row's steps rather than one a row: a
        // stroke selects its track, which rebuilds the rows under it.
        StepPaintArea {
            objectName: "stemPaint"
            x: stemRack.stepsX
            width: stemRack.stepsWidth; height: stemRack.height
            count: stemRack.count
            stride: stemRack.stride
            scrollX: stemRack.scrollX
            focusHome: root.focusHome
            rowAt: function(y) {
                const row = Math.floor(y / (stemRackBox.rowHeight + stemRack.spacing))
                return row >= 0 && row < patternModel.trackerHeads.length ? row : -1
            }
            function trackOf(row) { return patternModel.trackerHeads[row].track }
            isLit: (row, step) => patternModel.stemStep(trackOf(row), step)
            write: (row, step, on) => patternModel.setStemStep(trackOf(row), step, on, root.entryBase)
            // Shift and Ctrl mean what they mean in the grid, on the row's
            // own track: Shift puts the cursor on the step, Ctrl takes the
            // song there too.
            onModifiedPress: function(row, step, modifiers) {
                if (modifiers & Qt.ControlModifier) appController.seekToPatternStep(step)
                patternModel.selectChannelStep(trackOf(row), step)
            }
        }
        }
        // The edge under the rack: dragged, it sizes the rack alone, up to
        // scroll fewer rows, down for taller ones; a double-click gives back
        // 16 px rows.
        Item {
            id: stemRackSizer
            objectName: "stemRackSizer"
            Layout.fillWidth: true
            Layout.preferredHeight: 9
            Layout.maximumHeight: 9
            visible: patternModel.trackerHeads.length > 0
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width; height: 1
                color: rackSizeArea.pressed || rackSizeArea.containsMouse ? Theme.acid : Theme.line
                opacity: rackSizeArea.pressed ? 1 : rackSizeArea.containsMouse ? 0.7 : 0.6
            }
            Rectangle {
                anchors.centerIn: parent
                width: 44; height: 5; radius: 2.5
                color: rackSizeArea.pressed || rackSizeArea.containsMouse ? Theme.acid : Theme.muted
                opacity: rackSizeArea.pressed ? 1 : rackSizeArea.containsMouse ? 0.9 : 0.5
            }
            MouseArea {
                id: rackSizeArea
                objectName: "stemRackSizeArea"
                anchors.fill: parent
                anchors.topMargin: -2; anchors.bottomMargin: -2
                hoverEnabled: true
                preventStealing: true
                cursorShape: Qt.SizeVerCursor
                property real pressY: 0
                property bool moved: false
                onPressed: function(mouse) {
                    pressY = mapToItem(root, mouse.x, mouse.y).y
                    moved = false
                    rackSizing.height0 = stemRackBox.shownHeight
                    rackSizing.height = stemRackBox.shownHeight
                    rackSizing.active = true
                }
                onPositionChanged: function(mouse) {
                    if (!pressed) return
                    const delta = mapToItem(root, mouse.x, mouse.y).y - pressY
                    moved = moved || Math.abs(delta) >= 2
                    if (moved) rackSizing.height = Math.max(16, Math.min(stemRackBox.mostHeight,
                                                                         rackSizing.height0 + delta))
                }
                // Only a drag sizes: a click, or a double-click's presses,
                // leave the height as it was.
                onReleased: {
                    const height = rackSizing.height
                    rackSizing.active = false
                    if (moved) root.stemRackHeightPicked(Math.abs(height - stemRackBox.naturalHeight) < 0.5 ? 0 : height)
                }
                onCanceled: rackSizing.active = false
                onDoubleClicked: root.stemRackHeightPicked(0)
            }
            Accessible.role: Accessible.Separator
            Accessible.name: "Size the track list"
        }
        Item {
            id: stepGrid
            objectName: "stepGrid"
            GestureHints { title: qsTr("STEP GRID"); gestures: root.paintGestures }
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            // One column per step of the open pattern: sixteen in 4/4,
            // fourteen for a 7/8 bar, or whatever its LEN says. The columns
            // share the width while they stay readable; a longer pattern
            // keeps them readable and the grid scrolls sideways instead.
            readonly property int count: patternModel.stepCount
            readonly property real gap: 5
            readonly property real stride:
                Math.max(30 + gap, (width + gap) / Math.max(1, count))
            readonly property real maxScroll: Math.max(0, count * stride - gap - width)
            property real scrollX: 0
            onMaxScrollChanged: scrollX = Math.max(0, Math.min(scrollX, maxScroll))
            // Only the columns in view, and a margin either side, are built,
            // so a pattern of any length costs what fits on screen. The
            // window keeps its size as it scrolls, so its cells are reused
            // rather than built again.
            readonly property int built:
                Math.min(count, Math.ceil(width / stride) + 1 + 2 * 64)
            readonly property int first: Math.max(0, Math.min(count - built,
                Math.floor(scrollX / stride) - 64))
            // Scrolls a column into view.
            function reveal(step) {
                if (step < 0 || maxScroll <= 0) return
                var left = step * stride
                if (left < scrollX) scrollX = left
                else if (left + stride - gap > scrollX + width)
                    scrollX = Math.min(maxScroll, left + stride - gap - width)
            }
            function scrollBy(pixels) {
                scrollX = Math.max(0, Math.min(maxScroll, scrollX + pixels))
            }
            Connections {
                target: patternModel
                function onSelectionChanged() { stepGrid.reveal(patternModel.selectedStep) }
            }
            Connections {
                target: root
                function onPlayRowChanged() { if (transport.playing) stepGrid.reveal(root.playRow) }
            }
            // A rewind or a seek while stopped lands the editors on the step too.
            Connections {
                target: appController
                function onPlayheadJumped() {
                    if (appController.followPlayback) stepGrid.reveal(root.playRow)
                }
            }
            WheelHandler {
                enabled: stepGrid.maxScroll > 0
                onWheel: function(event) {
                    var delta = event.angleDelta.x !== 0 ? event.angleDelta.x : event.angleDelta.y
                    stepGrid.scrollBy(-delta / 120 * stepGrid.stride * 4)
                }
            }
            Repeater {
                model: stepGrid.built
                Rectangle {
                    id: cell
                    required property int index
                    readonly property int step: stepGrid.first + index
                    readonly property var row: patternModel.revision, root.stepRow(step)
                    readonly property bool active: row.active === true
                    readonly property bool selected: patternModel.selectedStep === step
                    readonly property bool onBeat: step % 4 === 0
                    readonly property bool playhead: root.playRow === step
                    objectName: "step" + step
                    x: step * stepGrid.stride - stepGrid.scrollX
                    width: stepGrid.stride - stepGrid.gap; height: stepGrid.height
                    radius: 5
                    color: active ? Theme.acid : (onBeat ? Theme.raised : Theme.panel)
                    border.width: selected ? 2 : 1
                    border.color: selected ? Theme.amber
                                  : (playhead ? Theme.ink : (onBeat ? Theme.gridStrong : Theme.line))

                    // Velocity meter. A fuller cell always means a louder
                    // step: tall cells dim the headroom above the level,
                    // compact ones carry a bar along the bottom.
                    readonly property real velocity: row ? row.velocity : 0
                    readonly property bool tall: height > 130
                    Rectangle {
                        visible: cell.active && cell.tall
                        anchors.top: parent.top; anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 2
                        height: Math.max(0, (parent.height - 4) * (1 - cell.velocity))
                        radius: 4
                        color: Theme.onAccent; opacity: 0.55
                    }
                    Rectangle {
                        visible: cell.active && !cell.tall
                        anchors.bottom: parent.bottom; anchors.bottomMargin: 4
                        anchors.left: parent.left; anchors.leftMargin: 5
                        width: (parent.width - 10) * cell.velocity
                        height: 3; radius: 2
                        color: Theme.onAccent; opacity: 0.55
                    }

                    Label {
                        anchors.top: parent.top; anchors.topMargin: 6
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: Format.fmt2(cell.step + 1)
                        color: cell.active ? (cell.tall && cell.velocity < 0.92
                                              ? Theme.ink : Theme.onAccent)
                                           : (cell.onBeat ? Theme.ink : Theme.muted)
                        font.family: Theme.mono; font.pixelSize: 11
                        font.bold: cell.onBeat
                    }
                    Label {
                        visible: cell.active
                        anchors.bottom: parent.bottom; anchors.bottomMargin: 11
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: cell.row ? cell.row.noteName : ""
                        color: Theme.onAccent; font.family: Theme.mono
                        font.pixelSize: 10; font.bold: true
                    }
                    // Lock and ratchet badges: the two things a step can
                    // carry that the note name alone does not reveal.
                    Rectangle {
                        visible: cell.row !== undefined && cell.row.hasLock === true
                        anchors.top: parent.top; anchors.right: parent.right
                        anchors.margins: 4
                        width: 6; height: 6; radius: 3; color: Theme.onAccent
                    }
                    Label {
                        visible: cell.row !== undefined && cell.row.ratchets > 1
                        anchors.top: parent.top; anchors.left: parent.left
                        anchors.margins: 4
                        text: "×" + (cell.row ? cell.row.ratchets : "")
                        color: Theme.onAccent; font.pixelSize: 9; font.bold: true
                    }
                    // Playhead marker across the top edge.
                    Rectangle {
                        visible: cell.playhead
                        anchors.top: parent.top; anchors.left: parent.left
                        anchors.right: parent.right
                        height: 3; radius: 2; color: Theme.ink
                    }
                }
            }
            // A new step is written in the octave the tracker types in, and
            // the first a stroke lights is heard as it lands.
            StepPaintArea {
                objectName: "stepPaint"
                anchors.fill: parent
                count: stepGrid.count
                stride: stepGrid.stride
                scrollX: stepGrid.scrollX
                focusHome: root.focusHome
                isLit: (row, step) => patternModel.hasStep(step)
                write: (row, step, on) => patternModel.setStep(step, on, root.entryBase)
                onModifiedPress: function(row, step, modifiers) {
                    // Ctrl jumps the song to this column of the pass of the
                    // pattern it is already in, engine and all, in whatever
                    // meter; Shift only puts the cursor there.
                    if (modifiers & Qt.ControlModifier) appController.seekToPatternStep(step)
                    patternModel.selectStep(step)
                }
            }
            ScrollBar {
                id: stepGridBar
                objectName: "stepGridScroll"
                anchors.left: parent.left; anchors.right: parent.right
                anchors.bottom: parent.bottom
                z: 2
                orientation: Qt.Horizontal
                policy: ScrollBar.AlwaysOn
                visible: stepGrid.maxScroll > 0
                readonly property real span: stepGrid.maxScroll + stepGrid.width
                size: span > 0 ? stepGrid.width / span : 1
                Binding on position {
                    when: !stepGridBar.pressed
                    value: stepGridBar.span > 0 ? stepGrid.scrollX / stepGridBar.span : 0
                }
                onPositionChanged: if (pressed) stepGrid.scrollX = position * span
            }
        }
    }

    // -------------------------------------------- tracker + piano roll
    SplitView {
        id: editorSplit
        objectName: "editorSplit"
        Layout.row: editorDock.rowOf("split")
        // Sharing ALL with the other editors, enough height that every
        // tracker row is readable rather than a sliver. In a view of its own
        // (PIANO, TRACKER, SCORE) the editor is what the view is for: the
        // roll keeps 150 px of lanes above its controller lane, a staff its
        // room, and the panels under it scroll before it shrinks further.
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.minimumHeight: root.view === "ALL" ? 250 : 290
        orientation: Qt.Horizontal
        visible: root.showTracker || root.showRoll || root.showScore

        Rectangle {
            id: trackerPanel
            objectName: "trackerView"
            visible: root.showTracker
            SplitView.fillWidth: root.view === "TRACKER"
            SplitView.preferredWidth: 340
            SplitView.minimumWidth: 260
            color: Theme.panel; radius: 6; border.color: Theme.line; clip: true
            // Every stem of the open pattern is a channel, side by side, the
            // way a tracker has always been read: across for what plays
            // together, down for time. The selected channel is the one the
            // keys write into; Tab and Shift+Tab move between channels.
            // The channels' names and selection, read once for the tracker;
            // each cell reads its own row (trackerCell), for the same reason
            // as root.stepRow.
            readonly property var channels: patternModel.trackerHeads
            readonly property int channelCount: channels.length
            readonly property real rowNumberWidth: 30
            readonly property real channelWidth:
                Math.max(128, (trackerScroll.width - rowNumberWidth)
                              / Math.max(1, channelCount))
            readonly property real headerHeight: 20
            // Rows keep a readable height and the view scrolls once they
            // stop fitting, rather than shrinking a long pattern to specks.
            readonly property int fitHeight:
                Math.floor((trackerScroll.height - headerHeight)
                           / Math.max(1, patternModel.stepCount))
            readonly property int rowHeight: fitHeight >= 11 ? fitHeight : 14
            readonly property int rowFont: Math.max(9, Math.min(13, rowHeight - 3))
            function selectedChannel() {
                var channels = trackerPanel.channels
                for (var c = 0; c < channels.length; ++c)
                    if (channels[c].selected) return c
                return 0
            }
            // Keeps a row (and the selected channel) on screen.
            function reveal(step) {
                if (step < 0) return
                var top = headerHeight + step * rowHeight
                var view = trackerScroll.height
                if (top - headerHeight < trackerScroll.contentY)
                    trackerScroll.contentY = Math.max(0, top - headerHeight)
                else if (top + rowHeight > trackerScroll.contentY + view)
                    trackerScroll.contentY = Math.min(
                        Math.max(0, trackerScroll.contentHeight - view),
                        top + rowHeight - view)
                var left = rowNumberWidth + selectedChannel() * channelWidth
                if (left - rowNumberWidth < trackerScroll.contentX)
                    trackerScroll.contentX = Math.max(0, left - rowNumberWidth)
                else if (left + channelWidth > trackerScroll.contentX + trackerScroll.width)
                    trackerScroll.contentX = left + channelWidth - trackerScroll.width
            }
            Connections {
                target: patternModel
                function onSelectionChanged() { trackerPanel.reveal(patternModel.selectedStep) }
            }
            Connections {
                target: appController
                function onPatternPlayheadChanged() {
                    if (transport.playing)
                        trackerPanel.reveal(Math.floor(appController.patternPlayStep))
                }
                function onPlayheadJumped() {
                    if (appController.followPlayback)
                        trackerPanel.reveal(Math.floor(appController.patternPlayStep))
                }
            }
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 6
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    Label { text: qsTr("TRACKER"); color: Theme.ink; font.bold: true
                        font.pixelSize: 12; font.letterSpacing: 1 }
                    Item { Layout.fillWidth: true }
                    // The letter keys write in this octave. Without
                    // it a typed note is a guess about where it lands.
                    Chip {
                        objectName: "octaveDown"; text: qsTr("OCT-")
                        onClicked: root.octavePicked(Math.max(0, root.entryOctave - 1))
                    }
                    Label {
                        objectName: "octaveReadout"
                        text: "O" + root.entryOctave; color: Theme.amber
                        font.family: Theme.mono; font.pixelSize: 11; font.bold: true
                    }
                    Chip {
                        objectName: "octaveUp"; text: qsTr("OCT+")
                        onClicked: root.octavePicked(Math.min(8, root.entryOctave + 1))
                    }
                }
                Flickable {
                    id: trackerScroll
                    objectName: "trackerScroll"
                    GestureHints {
                        title: qsTr("TRACKER")
                        gestures: [{ mods: "", act: Hints.click, says: qsTr("writes or picks") },
                                   { mods: "", act: qsTr("drag ↕"), says: qsTr("changes value") },
                                   { mods: "", act: Hints.rightClick, says: qsTr("clears") },
                                   { mods: "", act: "Z–M", says: qsTr("types notes") },
                                   { mods: "Ctrl", act: "←/→", says: qsTr("moves octave") },
                                   { mods: "", act: "Tab", says: qsTr("next channel") }]
                    }
                    Layout.fillWidth: true; Layout.fillHeight: true
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentWidth: trackerPanel.rowNumberWidth
                                  + trackerPanel.channelCount * trackerPanel.channelWidth
                    contentHeight: trackerPanel.headerHeight
                                   + patternModel.stepCount * trackerPanel.rowHeight
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

                    // Every row is shown, empty ones included — a tracker
                    // that hides its empty rows is not a tracker.
                    Item {
                        id: trackerRows
                        objectName: "trackerRows"
                        y: trackerPanel.headerHeight
                        width: trackerScroll.contentWidth
                        height: patternModel.stepCount * trackerPanel.rowHeight
                        readonly property int rowFont: trackerPanel.rowFont
                        // Only the rows in view, and a margin above and
                        // below, are built, so a pattern of any length costs
                        // what fits on screen; the window keeps its size as
                        // it scrolls, so its rows are reused.
                        readonly property int built: Math.min(patternModel.stepCount,
                            Math.ceil(trackerScroll.height / trackerPanel.rowHeight) + 1 + 2 * 64)
                        readonly property int first: Math.max(0,
                            Math.min(patternModel.stepCount - built,
                                     Math.floor(trackerScroll.contentY / trackerPanel.rowHeight)
                                     - 64))
                        Repeater {
                            model: trackerRows.built
                            Rectangle {
                                id: trackRow
                                required property int index
                                readonly property int step: trackerRows.first + index
                                readonly property var row:
                                    patternModel.revision, root.stepRow(step)
                                readonly property bool selected: patternModel.selectedStep === step
                                readonly property bool playhead: root.playRow === step
                                readonly property int rowFont: trackerPanel.rowFont
                                objectName: "trackerRow" + step
                                y: step * trackerPanel.rowHeight
                                width: trackerRows.width
                                height: trackerPanel.rowHeight
                                color: playhead ? Theme.playRow
                                       : (selected ? Theme.selectedRow
                                          : (step % 4 === 0 ? Theme.beatRow : "transparent"))
                                // A press anywhere on the row that no
                                // column takes moves the cursor there.
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        root.focusHome.forceActiveFocus()
                                        patternModel.selectStep(trackRow.step)
                                    }
                                }
                                Repeater {
                                    model: trackerPanel.channelCount
                                    Item {
                                        id: channelCell
                                        required property int index
                                        readonly property var channel:
                                            trackerPanel.channels[index]
                                        readonly property bool editing:
                                            channel !== undefined && channel.selected
                                        // The selected channel shows the live
                                        // row, so its edits read back at once.
                                        readonly property var cell: editing ? trackRow.row
                                            : (channel !== undefined
                                               ? (patternModel.revision,
                                                  patternModel.trackerCell(channel.track,
                                                                           trackRow.step))
                                               : undefined)
                                        readonly property bool active:
                                            cell !== undefined && cell.active
                                        // Moves the cursor onto this channel.
                                        // True when it was elsewhere, so the
                                        // press is only a move, not an edit.
                                        function claim() {
                                            root.focusHome.forceActiveFocus()
                                            if (editing) {
                                                patternModel.selectStep(trackRow.step)
                                                return false
                                            }
                                            patternModel.selectChannelStep(index, trackRow.step)
                                            return true
                                        }
                                        objectName: "trackerChannel" + index + "-" + trackRow.step
                                        x: trackerPanel.rowNumberWidth
                                           + index * trackerPanel.channelWidth
                                        width: trackerPanel.channelWidth; height: parent.height
                                        Rectangle {
                                            anchors.left: parent.left; anchors.top: parent.top
                                            anchors.bottom: parent.bottom
                                            width: 1; color: Theme.line
                                        }
                                        Rectangle {
                                            visible: channelCell.editing && trackRow.selected
                                            anchors.left: parent.left; anchors.top: parent.top
                                            anchors.bottom: parent.bottom
                                            width: 2; color: Theme.amber
                                        }
                                        // The note column is where a tracker
                                        // is written, so it takes input: a
                                        // click puts the entry octave's root
                                        // on the row, a drag moves the pitch
                                        // by semitones, and a right-click
                                        // empties the row.
                                        Item {
                                            objectName: channelCell.editing
                                                        ? "trackerNote" + trackRow.step
                                                        : "trackerNote" + channelCell.index
                                                          + "-" + trackRow.step
                                            x: 8; width: 54; height: parent.height
                                            Label {
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: channelCell.cell ? channelCell.cell.noteName
                                                                       : "---"
                                                color: channelCell.active ? Theme.acid : Theme.gridStrong
                                                font.family: Theme.mono
                                                font.pixelSize: trackRow.rowFont
                                                font.bold: channelCell.active
                                            }
                                            MouseArea {
                                                anchors.fill: parent
                                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                                cursorShape: Qt.PointingHandCursor
                                                // A drag here edits; it never
                                                // scrolls the rows.
                                                preventStealing: true
                                                property real anchorY: 0
                                                property int anchorKey: 60
                                                property bool live: false
                                                onPressed: function(mouse) {
                                                    live = !channelCell.claim()
                                                    if (!live) return
                                                    songModel.beginGesture()
                                                    if (mouse.button === Qt.RightButton) {
                                                        patternModel.clearStep(trackRow.step)
                                                        return
                                                    }
                                                    anchorY = mouse.y
                                                    if (trackRow.row && trackRow.row.active) {
                                                        // A filled row is selected and
                                                        // heard; its pitch (a chord's
                                                        // voices included) is only
                                                        // touched by a drag.
                                                        anchorKey = trackRow.row.key
                                                        patternModel.selectStep(trackRow.step)
                                                        appController.auditionStep(trackRow.step)
                                                        return
                                                    }
                                                    anchorKey = root.entryBase
                                                    root.noteWritten(trackRow.step, anchorKey)
                                                }
                                                onPositionChanged: function(mouse) {
                                                    if (!live || !pressed
                                                        || mouse.buttons !== Qt.LeftButton)
                                                        return
                                                    var moved = Math.round((anchorY - mouse.y) / 6)
                                                    if (moved === 0) return
                                                    patternModel.setStepKey(trackRow.step,
                                                                            anchorKey + moved)
                                                }
                                                onReleased: if (live) songModel.endGesture()
                                                onCanceled: if (live) songModel.endGesture()
                                            }
                                        }
                                        Item {
                                            objectName: channelCell.editing
                                                        ? "trackerVel" + trackRow.step
                                                        : "trackerVel" + channelCell.index
                                                          + "-" + trackRow.step
                                            x: 64; width: 28; height: parent.height
                                            Label {
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: channelCell.cell
                                                      ? channelCell.cell.velocityHex : "--"
                                                color: channelCell.active ? Theme.ink : Theme.gridStrong
                                                font.family: Theme.mono
                                                font.pixelSize: trackRow.rowFont
                                            }
                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.SizeVerCursor
                                                preventStealing: true
                                                property real anchorY: 0
                                                property real anchorVel: 0.9
                                                property bool live: false
                                                onPressed: function(mouse) {
                                                    live = !channelCell.claim()
                                                        && trackRow.row && trackRow.row.active
                                                    if (!live) return
                                                    songModel.beginGesture()
                                                    anchorY = mouse.y
                                                    anchorVel = trackRow.row.velocity
                                                }
                                                onPositionChanged: function(mouse) {
                                                    if (!live || !pressed) return
                                                    var next = anchorVel + (anchorY - mouse.y) / 40
                                                    patternModel.setSelectedVelocity(
                                                        Math.max(0, Math.min(1, next)))
                                                }
                                                onReleased: if (live) songModel.endGesture()
                                                onCanceled: if (live) songModel.endGesture()
                                            }
                                        }
                                        Item {
                                            objectName: channelCell.editing
                                                        ? "trackerFx" + trackRow.step
                                                        : "trackerFx" + channelCell.index
                                                          + "-" + trackRow.step
                                            x: 96; width: parent.width - 100
                                            height: parent.height
                                            Label {
                                                anchors.verticalCenter: parent.verticalCenter
                                                text: channelCell.cell
                                                      ? channelCell.cell.lockText : "---"
                                                color: channelCell.cell && channelCell.cell.hasLock
                                                       ? Theme.amber : Theme.gridStrong
                                                font.family: Theme.mono
                                                font.pixelSize: trackRow.rowFont
                                                font.bold: channelCell.cell
                                                           && channelCell.cell.hasLock
                                            }
                                            MouseArea {
                                                anchors.fill: parent
                                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                                cursorShape: Qt.SizeVerCursor
                                                preventStealing: true
                                                property real anchorY: 0
                                                property real anchorValue: 0.75
                                                property bool live: false
                                                onPressed: function(mouse) {
                                                    live = !channelCell.claim()
                                                        && trackRow.row && trackRow.row.active
                                                    if (!live) return
                                                    if (mouse.button === Qt.RightButton) {
                                                        live = false
                                                        patternModel.clearSelectedLock()
                                                        return
                                                    }
                                                    songModel.beginGesture()
                                                    anchorY = mouse.y
                                                    if (!trackRow.row.hasLock)
                                                        patternModel.setSelectedLock(
                                                            0, 0.75, false)
                                                    anchorValue = patternModel.selected.lockValue
                                                                  !== undefined
                                                        ? patternModel.selected.lockValue
                                                        : 0.75
                                                }
                                                onPositionChanged: function(mouse) {
                                                    if (!live || !pressed) return
                                                    if (!(mouse.buttons & Qt.LeftButton)) return
                                                    var next = anchorValue
                                                               + (anchorY - mouse.y) / 40
                                                    patternModel.setSelectedLock(
                                                        0, Math.max(0, Math.min(1, next)),
                                                        false)
                                                }
                                                onReleased: if (live) songModel.endGesture()
                                                onCanceled: if (live) songModel.endGesture()
                                            }
                                        }
                                    }
                                }
                                // The row number stays put while the
                                // channels scroll sideways under it.
                                Rectangle {
                                    x: trackerScroll.contentX
                                    width: trackerPanel.rowNumberWidth; height: parent.height
                                    color: trackRow.playhead ? Theme.acid : Theme.panel
                                    Label {
                                        anchors.verticalCenter: parent.verticalCenter
                                        x: 2
                                        text: trackRow.step.toString(16).toUpperCase()
                                                  .padStart(2, "0")
                                        color: trackRow.playhead ? Theme.bg
                                               : (trackRow.step % 4 === 0 ? Theme.ink : Theme.muted)
                                        font.family: Theme.mono
                                        font.pixelSize: trackRow.rowFont
                                    }
                                }
                            }
                        }
                    }
                    // The channel names stay on top while the rows scroll
                    // under them; a name picks that channel.
                    Rectangle {
                        objectName: "trackerHeader"
                        y: trackerScroll.contentY; z: 2
                        width: trackerScroll.contentWidth
                        height: trackerPanel.headerHeight
                        color: Theme.gridline
                        Repeater {
                            model: trackerPanel.channelCount
                            Rectangle {
                                id: channelHead
                                required property int index
                                readonly property var channel:
                                    trackerPanel.channels[index]
                                objectName: "trackerChannelName" + index
                                x: trackerPanel.rowNumberWidth + index * trackerPanel.channelWidth
                                width: trackerPanel.channelWidth; height: parent.height
                                color: channel !== undefined && channel.selected
                                       ? Theme.lockRow : "transparent"
                                border.color: Theme.line
                                Label {
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: 8; width: parent.width - 12
                                    text: channelHead.channel !== undefined
                                          ? channelHead.channel.name : ""
                                    elide: Text.ElideRight
                                    color: channelHead.channel !== undefined
                                           && channelHead.channel.selected
                                           ? Theme.acid : Theme.muted
                                    font.family: Theme.mono; font.pixelSize: 10; font.bold: true
                                }
                                TrackNameMouseArea {
                                    track: channelHead.index
                                    pickTrack: (track, menuAt) => {
                                        if (patternModel.selectedStep < 0) patternModel.selectStep(0)
                                        root.pickTrack(track, menuAt)
                                    }
                                }
                            }
                        }
                        Rectangle {
                            x: trackerScroll.contentX
                            width: trackerPanel.rowNumberWidth; height: parent.height
                            color: Theme.gridline
                            Label { anchors.centerIn: parent; text: qsTr("ROW"); color: Theme.muted
                                font.family: Theme.mono; font.pixelSize: 9 }
                        }
                    }
                }
            }
        }

        Rectangle {
            objectName: "pianoRollView"
            visible: root.showRoll
            SplitView.fillWidth: true
            color: Theme.panel; radius: 6; border.color: Theme.line; clip: true
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("PIANO ROLL"); color: Theme.ink; font.bold: true
                        font.pixelSize: 12; font.letterSpacing: 1 }
                    Item { Layout.fillWidth: true; Layout.minimumWidth: 0 }
                    Label {
                        objectName: "rollRange"
                        text: patternModel.lowKey + "-" + patternModel.highKey + qsTr(" KEYS")
                        color: Theme.muted; font.pixelSize: 9; font.family: Theme.mono
                    }
                    // The roll's pitch window moves an octave a press (or a
                    // semitone a wheel notch over the roll, an octave with
                    // Shift), so any of the 128 keys can be drawn on.
                    // Zoom: the pitch window narrower or wider, and the
                    // steps wider or back to fitting the roll (Alt and Ctrl
                    // with the wheel do the same under the pointer).
                    Chip {
                        objectName: "rollSpanIn"; text: "K−"
                        implicitHeight: 20; implicitWidth: 30
                        accessibleLabel: "Fewer keys, taller lanes"
                        enabled: patternModel.highKey - patternModel.lowKey > 12
                        onClicked: patternModel.zoomRoll(-6)
                    }
                    Chip {
                        objectName: "rollSpanOut"; text: "K+"
                        implicitHeight: 20; implicitWidth: 30
                        accessibleLabel: "More keys, shorter lanes"
                        enabled: patternModel.highKey - patternModel.lowKey < 127
                        onClicked: patternModel.zoomRoll(6)
                    }
                    Chip {
                        objectName: "rollZoomOut"; text: "−"
                        implicitHeight: 20; implicitWidth: 24
                        accessibleLabel: "Zoom the roll out"
                        enabled: rollArea.zoom > 1
                        onClicked: rollArea.setZoom(rollArea.zoom / 2)
                    }
                    Chip {
                        objectName: "rollZoomIn"; text: "+"
                        implicitHeight: 20; implicitWidth: 24
                        accessibleLabel: "Zoom the roll in"
                        enabled: rollArea.zoom < 8
                        onClicked: rollArea.setZoom(rollArea.zoom * 2)
                    }
                    Chip {
                        objectName: "rollDown"; text: "▼"
                        implicitHeight: 20; implicitWidth: 26
                        accessibleLabel: "Pitch window down an octave"
                        enabled: patternModel.lowKey > 0
                        onClicked: patternModel.scrollRoll(-12)
                    }
                    Chip {
                        objectName: "rollUp"; text: "▲"
                        implicitHeight: 20; implicitWidth: 26
                        accessibleLabel: "Pitch window up an octave"
                        enabled: patternModel.highKey < 127
                        onClicked: patternModel.scrollRoll(12)
                    }
                }
                Item {
                    id: rollArea
                    objectName: "rollArea"
                    // The keys down its left edge; the notes' own gestures
                    // are the roll's, inside it.
                    GestureHints {
                        title: qsTr("KEYS")
                        gestures: [{ mods: "", act: Hints.click, says: qsTr("plays it") },
                                   { mods: "Shift", act: Hints.click, says: qsTr("chooses its notes") },
                                   { mods: "", act: Hints.wheel, says: qsTr("scrolls") },
                                   { mods: "Shift", act: Hints.wheel, says: qsTr("by octave") },
                                   { mods: "Alt", act: Hints.wheel, says: qsTr("zooms keys") },
                                   { mods: "Ctrl", act: Hints.wheel, says: qsTr("zooms steps") }]
                    }
                    Layout.fillWidth: true; Layout.fillHeight: true
                    readonly property int lowKey: patternModel.lowKey
                    readonly property int keyCount:
                        Math.max(1, patternModel.highKey - patternModel.lowKey + 1)
                    readonly property real laneHeight: height / keyCount
                    readonly property real gutter: 42
                    readonly property int columns: Math.max(1, patternModel.stepCount)
                    // Columns share the width while they stay drawable; a
                    // longer pattern keeps them so and the roll scrolls
                    // sideways, its controller lane with it.
                    readonly property real viewWidth: Math.max(0, width - gutter)
                    // 1 fits the pattern (down to drawable columns); more
                    // widens every step and the roll scrolls.
                    property real zoom: 1
                    readonly property real laneWidth: Math.max(10, viewWidth / columns) * zoom
                    // Zooms keeping the step under `anchorX` (or the middle) put.
                    function setZoom(next, anchorX) {
                        var clamped = Math.max(1, Math.min(8, next))
                        if (clamped === zoom) return
                        var at = anchorX === undefined ? viewWidth / 2 : anchorX
                        var step = (scrollX + at) / laneWidth
                        zoom = clamped
                        scrollX = Math.max(0, Math.min(maxScroll, step * laneWidth - at))
                    }
                    readonly property real maxScroll: Math.max(0, columns * laneWidth - viewWidth)
                    property real scrollX: 0
                    onMaxScrollChanged: scrollX = Math.max(0, Math.min(scrollX, maxScroll))
                    // The columns whose bar lines are built: those in view.
                    readonly property int first: Math.floor(scrollX / laneWidth)
                    readonly property int last:
                        Math.min(columns, Math.ceil((scrollX + viewWidth) / laneWidth))
                    // Where step (or fraction of a step) `step` is drawn.
                    function stepX(step) { return gutter + step * laneWidth - scrollX }
                    // Scrolls a step into view.
                    function reveal(step) {
                        if (step < 0 || maxScroll <= 0) return
                        var left = step * laneWidth
                        if (left < scrollX) scrollX = left
                        else if (left + laneWidth > scrollX + viewWidth)
                            scrollX = Math.min(maxScroll, left + laneWidth - viewWidth)
                    }
                    Connections {
                        target: patternModel
                        function onSelectionChanged() { rollArea.reveal(patternModel.selectedStep) }
                    }
                    Connections {
                        target: root
                        function onPlayRowChanged() {
                            if (transport.playing) rollArea.reveal(root.playRow)
                        }
                    }
                    Connections {
                        target: appController
                        function onPlayheadJumped() {
                            if (appController.followPlayback) rollArea.reveal(root.playRow)
                        }
                    }
                    function isBlack(key) {
                        var pc = key % 12
                        return pc === 1 || pc === 3 || pc === 6 || pc === 8 || pc === 10
                    }
                    // Highest pitch on top, so the roll reads like a keyboard.
                    function laneY(key) {
                        return (patternModel.highKey - key) * laneHeight
                    }

                    // A wheel over the roll moves its pitch window.
                    WheelHandler {
                        objectName: "rollWheel"
                        property real pending: 0
                        onWheel: function(event) {
                            // Ctrl zooms the steps under the pointer, Alt
                            // the pitch window.
                            if (event.modifiers & Qt.ControlModifier) {
                                rollArea.setZoom(rollArea.zoom * (event.angleDelta.y > 0 ? 2 : 0.5),
                                                 event.x - rollArea.gutter)
                                return
                            }
                            if (event.modifiers & Qt.AltModifier) {
                                var delta = event.angleDelta.y !== 0 ? event.angleDelta.y : event.angleDelta.x
                                patternModel.zoomRoll(delta > 0 ? -6 : 6)
                                return
                            }
                            pending += event.angleDelta.y
                            // A sideways wheel moves along the pattern.
                            if (event.angleDelta.x !== 0) {
                                rollArea.scrollX = Math.max(0, Math.min(rollArea.maxScroll,
                                    rollArea.scrollX - event.angleDelta.x / 120
                                                       * rollArea.laneWidth * 4))
                                return
                            }
                            var notches = pending > 0 ? Math.floor(pending / 120)
                                                      : Math.ceil(pending / 120)
                            if (notches === 0) return
                            pending -= notches * 120
                            var per = (event.modifiers & Qt.ShiftModifier) ? 12 : 1
                            patternModel.scrollRoll(notches * per)
                        }
                    }
                    // Keyboard gutter: without it a block's pitch is a guess.
                    Repeater {
                        model: rollArea.keyCount
                        Rectangle {
                            required property int index
                            readonly property int key: patternModel.highKey - index
                            objectName: "rollKey" + key
                            // Above the notes, which scroll under it.
                            z: 2
                            x: 0; y: index * rollArea.laneHeight
                            width: rollArea.gutter; height: rollArea.laneHeight
                            color: rollArea.isBlack(key) ? Theme.blackKey : Theme.whiteKey
                            Rectangle { anchors.bottom: parent.bottom
                                width: parent.width; height: 1; color: Theme.well }
                            Label {
                                visible: key % 12 === 0 && rollArea.laneHeight > 8
                                anchors.right: parent.right; anchors.rightMargin: 5
                                anchors.verticalCenter: parent.verticalCenter
                                text: "C" + (key / 12 - 1)
                                color: Theme.ink; font.pixelSize: 9; font.family: Theme.mono
                                font.bold: true
                            }
                            // Every note of this pitch chosen, with others:
                            // the key is washed amber, with a solid edge, so
                            // it reads at a lane only a few pixels tall.
                            Item {
                                objectName: "rollKeyChosen" + key
                                visible: patternModel.noteSelectionRevision >= 0
                                         && patternModel.revision >= 0
                                         && patternModel.noteSelectionCount > 1
                                         && patternModel.isPitchChosen(key)
                                anchors.fill: parent
                                Rectangle { anchors.fill: parent; color: Theme.amber; opacity: 0.35 }
                                Rectangle { anchors.right: parent.right
                                    width: 3; height: parent.height; color: Theme.amber }
                            }
                            // A press sounds the key; with Shift it chooses
                            // every note of the pitch instead, silently.
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onPressed: function(mouse) {
                                    root.focusHome.forceActiveFocus()
                                    if (mouse.modifiers & Qt.ShiftModifier)
                                        patternModel.togglePitchSelection(key)
                                    else
                                        appController.auditionKey(key, true)
                                }
                                onReleased: appController.releaseAudition()
                                onCanceled: appController.releaseAudition()
                            }
                        }
                    }
                    // Pitch lanes, banded like keys so octaves are readable.
                    Repeater {
                        model: rollArea.keyCount
                        Rectangle {
                            required property int index
                            readonly property int key: patternModel.highKey - index
                            x: rollArea.gutter; y: index * rollArea.laneHeight
                            width: rollArea.width - rollArea.gutter
                            height: rollArea.laneHeight
                            color: rollArea.isBlack(key) ? Theme.stripe : "transparent"
                            Rectangle {
                                visible: key % 12 === 0
                                anchors.bottom: parent.bottom
                                width: parent.width; height: 1; color: Theme.gridStrong
                            }
                        }
                    }
                    Rectangle {
                        x: rollArea.gutter - 1; y: 0; z: 2
                        width: 1; height: rollArea.height; color: Theme.well
                    }
                    // Bar lines every four steps.
                    Repeater {
                        model: Math.max(0, rollArea.last - rollArea.first + 1)
                        Rectangle {
                            required property int index
                            readonly property int column: rollArea.first + index
                            x: rollArea.stepX(column)
                            y: 0; width: 1; height: rollArea.height
                            color: column % 4 === 0 ? Theme.gridStrong : Theme.gridline
                        }
                    }
                    // Notes, drawn on the lane the gutter labels.
                    // A chord is drawn as every voice it sounds.
                    Repeater {
                        model: patternModel
                        Item {
                            id: rollNote
                            required property int step
                            required property int duration
                            required property var voiceKeys
                            // Each voice of a chord keeps its own length and
                            // velocity: a bar as long as that voice lasts,
                            // as strong as it was struck.
                            required property var voiceLengths
                            required property var voiceVelocities
                            objectName: "rollNote" + step
                            x: rollArea.stepX(step) + 1
                            width: Math.max(6, duration / 120 * rollArea.laneWidth - 2)
                            height: rollArea.height
                            Repeater {
                                model: rollNote.voiceKeys
                                Rectangle {
                                    required property var modelData
                                    required property int index
                                    readonly property real voiceLength:
                                        rollNote.voiceLengths && index < rollNote.voiceLengths.length
                                        ? rollNote.voiceLengths[index] : rollNote.duration
                                    readonly property real voiceVelocity:
                                        rollNote.voiceVelocities
                                        && index < rollNote.voiceVelocities.length
                                        ? rollNote.voiceVelocities[index] : 1
                                    y: rollArea.laneY(modelData)
                                    width: Math.max(6, voiceLength / 120 * rollArea.laneWidth - 2)
                                    opacity: 0.45 + 0.55 * voiceVelocity
                                    height: Math.max(3, rollArea.laneHeight - 1)
                                    radius: 2
                                    objectName: "rollVoice" + rollNote.step + "_" + modelData
                                    // Chosen with others (Shift, or a band
                                    // dragged with Shift): outlined as well.
                                    readonly property bool chosen: patternModel.noteSelectionRevision >= 0
                                        && patternModel.noteSelectionCount > 1
                                        && patternModel.isNoteSelected(rollNote.step, modelData)
                                    // While notes are chosen the keys edit
                                    // them, not the cursor's step, so only
                                    // they are lit: amber is what will change.
                                    readonly property bool underCursor: patternModel.selectedStep === rollNote.step
                                        && patternModel.noteSelectionCount <= 1
                                    color: chosen || underCursor ? Theme.amber : Theme.acid
                                    border.color: chosen ? Theme.ink : "transparent"
                                    border.width: chosen ? 1 : 0
                                }
                            }
                        }
                    }
                    // Playhead across the roll.
                    Rectangle {
                        objectName: "rollPlayhead"
                        visible: root.playStep >= 0 && x >= rollArea.gutter - 1
                                 && x <= rollArea.width
                        x: rollArea.stepX(Math.min(rollArea.columns, root.playStep))
                        y: 0; width: 2; height: rollArea.height
                        color: transport.playing ? Theme.acid : Theme.ink; opacity: 0.95
                    }

                    // The roll is an editor, not a picture of one.
                    // Drawing adds one pitch, dragging edits one voice, and
                    // the right button erases only the voice under the pointer.
                    // The grid, tracker and inspector follow the same edit to
                    // the canonical pattern.
                    MouseArea {
                        id: rollInput
                        objectName: "rollInput"
                        GestureHints {
                            title: qsTr("PIANO ROLL")
                            gestures: [{ mods: "", act: Hints.drag, says: qsTr("draws") },
                                       { mods: "", act: qsTr("drag a note"), says: qsTr("moves it") },
                                       { mods: "", act: qsTr("drag its end"), says: qsTr("lengthens") },
                                       { mods: "", act: Hints.rightClick, says: qsTr("erases") },
                                       { mods: "Shift", act: Hints.click, says: qsTr("chooses") },
                                       { mods: "Shift", act: Hints.drag, says: qsTr("chooses a band") },
                                       { mods: "Ctrl", act: Hints.wheel, says: qsTr("zooms steps") }]
                        }
                        x: rollArea.gutter; y: 0
                        width: rollArea.width - rollArea.gutter
                        height: rollArea.height
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        hoverEnabled: true
                        cursorShape: Qt.CrossCursor
                        property int lastStep: -1
                        property int lastKey: -1
                        // The lane the pointer is over, so the roll
                        // can show which pitch a press would write.
                        property int hoverKey: keyAt(mouseY)
                        // 0 draws a phrase, 1 moves a note, 2 lengthens it,
                        // 3 moves every chosen note, 4 does nothing (a
                        // Shift-click chose a note), 5 drags a band that
                        // chooses the notes it covers.
                        property int dragMode: 0
                        property int movedSteps: 0
                        property int movedKeys: 0
                        property int dragStep: -1
                        property int grabKey: 0
                        property int dragKey: 0
                        property int originStep: -1
                        property real pressX: 0
                        property real pressY: 0
                        property bool moved: false
                        // Where the band being dragged reaches.
                        property real bandX: 0
                        property real bandY: 0

                        function stepAt(px) {
                            return Math.max(0, Math.min(rollArea.columns - 1,
                                Math.floor((px + rollArea.scrollX) / rollArea.laneWidth)))
                        }
                        function keyAt(py) {
                            return Math.max(0, Math.min(127, patternModel.highKey -
                                Math.floor(py / rollArea.laneHeight)))
                        }
                        function coveringNote(px, py) {
                            var key = keyAt(py)
                            // Match each voice's length, including its minimum
                            // visible size and the one-pixel drawing inset so
                            // the right edge remains easy to grab.
                            for (var i = rollArea.columns - 1; i >= 0; --i) {
                                var duration = patternModel.rollNoteDuration(i, key)
                                if (duration <= 0) continue
                                var start = i * rollArea.laneWidth - rollArea.scrollX
                                var width = Math.max(8, duration / 120 * rollArea.laneWidth)
                                if (px >= start - 1 && px <= start + width + 1) return i
                            }
                            return -1
                        }
                        function paint(mouse) {
                            var step = stepAt(mouse.x)
                            var key = keyAt(mouse.y)
                            if (step === lastStep && key === lastKey) return
                            lastStep = step
                            lastKey = key
                            if (mouse.buttons & Qt.RightButton) {
                                var hit = coveringNote(mouse.x, mouse.y)
                                if (hit >= 0) patternModel.eraseRollNote(hit, key)
                            } else {
                                patternModel.addRollNote(step, key)
                                appController.auditionStep(step)
                            }
                        }
                        onPressed: function(mouse) {
                            root.focusHome.forceActiveFocus()
                            // Keep pitch lanes fixed throughout an edit.
                            patternModel.scrollRoll(0)
                            songModel.beginGesture()
                            lastStep = -1
                            lastKey = -1
                            dragMode = 0
                            dragStep = -1
                            moved = false
                            pressX = mouse.x
                            pressY = mouse.y
                            bandX = mouse.x
                            bandY = mouse.y
                            var key = keyAt(mouse.y)
                            var hit = coveringNote(mouse.x, mouse.y)
                            if (mouse.button === Qt.RightButton) {
                                paint(mouse)
                                return
                            }
                            // Shift chooses notes: a click adds or takes away
                            // the one under it, a drag from an empty place
                            // chooses those inside the band.
                            if (mouse.modifiers & Qt.ShiftModifier) {
                                if (hit >= 0) {
                                    patternModel.selectNote(hit, key, true)
                                    dragMode = 4
                                } else {
                                    dragMode = 5
                                }
                                return
                            }
                            // A press on one of several chosen notes drags
                            // them all.
                            if (hit >= 0 && patternModel.noteSelectionCount > 1
                                    && patternModel.isNoteSelected(hit, key)) {
                                dragMode = 3
                                movedSteps = 0
                                movedKeys = 0
                                return
                            }
                            if (hit >= 0) patternModel.selectNote(hit, key, false)
                            else patternModel.clearNoteSelection()
                            if (hit >= 0) {
                                var dur = patternModel.rollNoteDuration(hit, key)
                                var end = hit + dur / 120
                                var xStep = (mouse.x + rollArea.scrollX) / rollArea.laneWidth
                                patternModel.selectStep(hit)
                                grabKey = key
                                dragKey = key
                                dragStep = hit
                                originStep = hit
                                var handle = Math.max(end - 0.25, hit + 0.55)
                                dragMode = xStep >= handle ? 2 : 1
                                return
                            }
                            paint(mouse)
                        }
                        onPositionChanged: function(mouse) {
                            if (!pressed) return
                            if (dragMode !== 0 && !moved) {
                                if (Math.abs(mouse.x - pressX) + Math.abs(mouse.y - pressY)
                                        < Qt.styleHints.startDragDistance) return
                                moved = true
                            }
                            if (dragMode === 4) return
                            if (dragMode === 5) {
                                bandX = mouse.x
                                bandY = mouse.y
                                return
                            }
                            if (dragMode === 3) {
                                const steps = Math.round((mouse.x - pressX) / rollArea.laneWidth)
                                const keys = keyAt(mouse.y) - keyAt(pressY)
                                if (steps === movedSteps && keys === movedKeys) return
                                if (patternModel.moveSelectedNotes(steps - movedSteps, keys - movedKeys)) {
                                    movedSteps = steps
                                    movedKeys = keys
                                }
                                return
                            }
                            if (dragMode === 2 && dragStep >= 0) {
                                var ticks = Math.round(
                                    ((mouse.x + rollArea.scrollX) / rollArea.laneWidth - dragStep) * 120)
                                patternModel.resizeRollNote(dragStep, dragKey, ticks)
                                return
                            }
                            if (dragMode === 1 && dragStep >= 0) {
                                var step = Math.max(0, Math.min(rollArea.columns - 1,
                                    originStep + Math.round((mouse.x - pressX) / rollArea.laneWidth)))
                                var key = Math.max(0, Math.min(127,
                                    grabKey + keyAt(mouse.y) - keyAt(pressY)))
                                if (step === dragStep && key === dragKey) return
                                if (patternModel.moveRollNote(dragStep, dragKey, step, key)) {
                                    dragStep = step
                                    dragKey = key
                                }
                                return
                            }
                            paint(mouse)
                        }
                        onReleased: function(mouse) {
                            if (dragMode === 5)
                                patternModel.selectNotesIn(stepAt(pressX), stepAt(mouse.x),
                                                           keyAt(pressY), keyAt(mouse.y), true)
                            lastStep = -1; lastKey = -1
                            dragMode = 0; dragStep = -1
                            songModel.endGesture()
                        }
                        onCanceled: {
                            lastStep = -1; lastKey = -1
                            dragMode = 0; dragStep = -1
                            songModel.endGesture()
                        }
                    }

                    // The band a Shift-drag chooses notes with.
                    Rectangle {
                        objectName: "rollBand"
                        visible: rollInput.pressed && rollInput.dragMode === 5
                        x: rollArea.gutter + Math.min(rollInput.pressX, rollInput.bandX)
                        y: Math.min(rollInput.pressY, rollInput.bandY)
                        width: Math.abs(rollInput.bandX - rollInput.pressX)
                        height: Math.abs(rollInput.bandY - rollInput.pressY)
                        color: Theme.amber; opacity: 0.15
                        border.color: Theme.amber; border.width: 1
                    }
                    // Where a press would land, so the pitch under
                    // the pointer is known before it is written.
                    Rectangle {
                        visible: rollInput.containsMouse
                        x: rollArea.gutter
                        y: rollArea.laneY(rollInput.hoverKey)
                        width: rollArea.width - rollArea.gutter
                        height: rollArea.laneHeight
                        color: Theme.amber; opacity: 0.10
                    }
                    ScrollBar {
                        id: rollBar
                        objectName: "rollScroll"
                        x: rollArea.gutter; width: rollArea.viewWidth
                        anchors.bottom: parent.bottom
                        z: 3
                        orientation: Qt.Horizontal
                        policy: ScrollBar.AlwaysOn
                        visible: rollArea.maxScroll > 0
                        readonly property real span: rollArea.maxScroll + rollArea.viewWidth
                        size: span > 0 ? rollArea.viewWidth / span : 1
                        Binding on position {
                            when: !rollBar.pressed
                            value: rollBar.span > 0 ? rollArea.scrollX / rollBar.span : 0
                        }
                        onPositionChanged: if (pressed) rollArea.scrollX = position * span
                    }
                }

                // The controller lane (wave 4.1): one controller of the open
                // pattern at a time - the wheel, the mod wheel, expression,
                // any other CC, or channel pressure - drawn under the roll on
                // the same columns. A drag draws a stroke, a drag that starts
                // on a point moves it, and the right button erases. Every
                // edit goes into the canonical pattern as one step of
                // history, and the engine plays it on its next block.
                ColumnLayout {
                    id: rollControls
                    objectName: "rollControls"
                    Layout.fillWidth: true
                    spacing: 3
                    // Every movement the pattern holds, whichever lane shows.
                    readonly property var marks: patternModel.controls
                    readonly property int count: marks.length
                    property string laneKind: "bend"
                    property int laneController: 1
                    // The note lanes edit the selected note's own pitch,
                    // timbre and pressure (its voice as the controller); the
                    // poly lane one key's pressure across the pattern.
                    readonly property bool noteLane: laneKind.indexOf("note") === 0
                    readonly property var selectedNote: patternModel.selected
                    readonly property bool bend: laneKind === "bend" || laneKind === "notepitch"
                    readonly property bool velocityLane: laneKind === "velocity"
                    readonly property string laneName: laneKind === "bend" ? "BEND"
                        : laneKind === "velocity" ? "VELOCITY"
                        : laneKind === "pressure" ? "PRESSURE"
                        : laneKind === "poly" ? "POLY"
                        : laneKind === "notepitch" ? "NOTE PITCH"
                        : laneKind === "notetimbre" ? "NOTE TIMBRE"
                        : laneKind === "notepressure" ? "NOTE PRESS"
                        : laneController === 1 ? "MOD"
                        : laneController === 11 ? "EXPR" : "CC"
                    readonly property var lanePoints: velocityLane ? patternModel.noteVelocities
                        : (noteLane ? patternModel.noteExpression : marks)
                        .filter(function(mark) {
                            return mark.kind === laneKind &&
                                   ((laneKind !== "cc" && laneKind !== "poly" && !noteLane) ||
                                    (noteLane ? mark.voice === laneController
                                              : mark.controller === laneController))
                        })
                    readonly property var noteNames: ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
                    function pick(name) {
                        if (name === "BEND") laneKind = "bend"
                        else if (name === "VELOCITY") laneKind = "velocity"
                        else if (name === "PRESSURE") laneKind = "pressure"
                        else if (name === "POLY") {
                            laneKind = "poly"
                            // The selected note's key, else middle C.
                            laneController = selectedNote && selectedNote.key !== undefined
                                ? selectedNote.key : 60
                        } else if (name.indexOf("NOTE") === 0) {
                            laneKind = name === "NOTE PITCH" ? "notepitch"
                                : name === "NOTE TIMBRE" ? "notetimbre" : "notepressure"
                            laneController = 0
                        } else {
                            laneKind = "cc"
                            laneController = name === "MOD" ? 1 : name === "EXPR" ? 11
                                : (laneController === 1 || laneController === 11 ? 7 : laneController)
                        }
                    }
                    // The next controller a lane may show: 0..119, never
                    // the sustain pedal, which the input keeps; a key for
                    // the poly lane.
                    function stepController(delta) {
                        var next = laneController + delta
                        if (laneKind === "poly") { laneController = Math.max(0, Math.min(127, next)); return }
                        if (next === 64) next += delta
                        laneController = Math.max(0, Math.min(119, next))
                    }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 5
                        Label { text: qsTr("CTRL"); color: Theme.muted; font.pixelSize: 9
                            font.bold: true; font.letterSpacing: 1 }
                        Picker {
                            objectName: "controllerLanePicker"
                            implicitHeight: 20
                            choices: ["BEND", "MOD", "EXPR", "CC", "PRESSURE", "POLY",
                                      "NOTE PITCH", "NOTE TIMBRE", "NOTE PRESS", "VELOCITY"]
                            value: rollControls.laneName
                            onPicked: function(name) { rollControls.pick(name) }
                        }
                        Chip {
                            objectName: "controllerNumberDown"
                            visible: rollControls.laneKind === "cc" || rollControls.laneKind === "poly"
                            text: "−"; implicitHeight: 20; implicitWidth: 22
                            accessibleLabel: "Lower controller number"
                            onClicked: rollControls.stepController(-1)
                        }
                        Label {
                            objectName: "controllerNumber"
                            visible: rollControls.laneKind === "cc" || rollControls.laneKind === "poly"
                            text: rollControls.laneKind === "poly"
                                ? rollControls.noteNames[rollControls.laneController % 12]
                                  + (Math.floor(rollControls.laneController / 12) - 1)
                                : qsTr("CC ") + rollControls.laneController
                            color: Theme.ink; font.pixelSize: 10; font.family: Theme.mono
                        }
                        Chip {
                            objectName: "controllerNumberUp"
                            visible: rollControls.laneKind === "cc" || rollControls.laneKind === "poly"
                            text: "+"; implicitHeight: 20; implicitWidth: 22
                            accessibleLabel: "Raise controller number"
                            onClicked: rollControls.stepController(1)
                        }
                        Label {
                            Layout.fillWidth: true; Layout.minimumWidth: 0
                            horizontalAlignment: Text.AlignRight; elide: Text.ElideRight
                            // An instruction, not gesture help: a note lane
                            // draws nothing until a note is chosen. The
                            // lane's gestures are on the hint line.
                            text: rollControls.noteLane && !(rollControls.selectedNote
                                                                 && rollControls.selectedNote.exists)
                                  ? qsTr("select a note to draw its own expression") : ""
                            color: Theme.muted; font.pixelSize: 9
                        }
                        Label {
                            objectName: "controllerPointCount"
                            text: rollControls.lanePoints.length + qsTr(" PTS")
                            color: Theme.muted; font.pixelSize: 9; font.family: Theme.mono
                        }
                    }
                    Rectangle {
                        id: laneArea
                        objectName: "controllerLane"
                        GestureHints {
                            title: rollControls.laneName
                            gestures: rollControls.velocityLane
                                ? [{ mods: "", act: Hints.drag, says: qsTr("sets velocity") }]
                                : [{ mods: "", act: Hints.drag, says: qsTr("draws") },
                                   { mods: "", act: qsTr("drag a point"), says: qsTr("moves it") },
                                   { mods: "", act: Hints.rightClick, says: qsTr("erases") }]
                        }
                        Layout.fillWidth: true
                        Layout.preferredHeight: 56; Layout.minimumHeight: 40
                        color: Theme.well; radius: 3
                        border.color: Theme.line
                        readonly property real plotX: rollArea.gutter
                        readonly property real plotWidth: width - rollArea.gutter
                        readonly property real ticks: Math.max(1, patternModel.patternTicks)
                        function xOf(tick) {
                            return plotX + tick / 120 * rollArea.laneWidth - rollArea.scrollX
                        }
                        // Where a level sits: the wheel from the middle, the
                        // rest from the floor.
                        function yOf(level) {
                            return rollControls.bend ? (1 - level) / 2 * (height - 4) + 2
                                                     : (1 - level) * (height - 4) + 2
                        }
                        // The wheel's rest line, or the floor.
                        Rectangle {
                            x: laneArea.plotX; width: laneArea.plotWidth; height: 1
                            y: rollControls.bend ? laneArea.height / 2 : laneArea.height - 2
                            color: Theme.line
                        }
                        Label {
                            x: 4; anchors.verticalCenter: parent.verticalCenter
                            text: rollControls.laneName
                            color: Theme.muted; font.pixelSize: 8; font.bold: true
                        }
                        Repeater {
                            model: rollControls.lanePoints
                            Rectangle {
                                required property var modelData
                                required property int index
                                objectName: "controllerPoint" + index
                                visible: x >= laneArea.plotX - 1 && x <= laneArea.width
                                readonly property real levelY: laneArea.yOf(modelData.level)
                                readonly property real base: rollControls.bend ? laneArea.height / 2
                                                                               : laneArea.height - 2
                                x: laneArea.xOf(modelData.tick) - 1
                                width: 3
                                y: Math.min(levelY, base)
                                height: Math.max(2, Math.abs(base - levelY))
                                color: rollControls.velocityLane ? Theme.acid
                                     : rollControls.noteLane ? Theme.record
                                     : rollControls.bend ? Theme.amber
                                     : rollControls.laneKind === "cc" ? Theme.blue : Theme.acid
                            }
                        }
                        MouseArea {
                            id: laneInput
                            objectName: "controllerLaneInput"
                            x: laneArea.plotX; width: laneArea.plotWidth; height: parent.height
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            cursorShape: Qt.CrossCursor
                            property int lastTick: -1
                            property real lastLevel: 0
                            property int grabbed: -1
                            property bool erasing: false
                            function tickAt(px) {
                                return Math.max(0, Math.min(laneArea.ticks - 1,
                                    Math.round((px + rollArea.scrollX) / rollArea.laneWidth * 120)))
                            }
                            function levelAt(py) {
                                var h = laneArea.height - 4
                                var unit = Math.max(0, Math.min(1, 1 - (py - 2) / h))
                                return rollControls.bend ? unit * 2 - 1 : unit
                            }
                            // The lane's point within a few pixels, or -1.
                            function pointNear(px) {
                                var best = -1, distance = 6
                                var points = rollControls.lanePoints
                                for (var i = 0; i < points.length; ++i) {
                                    var d = Math.abs(points[i].tick / 120 * rollArea.laneWidth
                                                     - rollArea.scrollX - px)
                                    if (d <= distance) { distance = d; best = points[i].tick }
                                }
                                return best
                            }
                            function erase(fromPx, toPx) {
                                var from = tickAt(Math.min(fromPx, toPx) - 5)
                                var to = tickAt(Math.max(fromPx, toPx) + 5)
                                patternModel.eraseControls(rollControls.laneKind,
                                                           rollControls.laneController, from, to)
                            }
                            // The velocity lane: the note on the step under the
                            // pointer takes the level it is at.
                            property int lastVelocityStep: -1
                            function setVelocity(px, py) {
                                var step = Math.floor(tickAt(px) / 120)
                                if (!patternModel.hasStep(step)) return
                                lastVelocityStep = step
                                patternModel.setStepVelocity(step, Math.max(0.01, levelAt(py)))
                            }
                            onPressed: function(mouse) {
                                if (root.focusHome) root.focusHome.forceActiveFocus()
                                songModel.beginGesture()
                                if (rollControls.velocityLane) {
                                    lastVelocityStep = -1
                                    if (mouse.button === Qt.LeftButton) setVelocity(mouse.x, mouse.y)
                                    return
                                }
                                grabbed = -1
                                erasing = mouse.button === Qt.RightButton
                                lastTick = tickAt(mouse.x)
                                lastLevel = levelAt(mouse.y)
                                if (erasing) { erase(mouse.x, mouse.x); return }
                                var hit = pointNear(mouse.x)
                                if (hit >= 0) {
                                    grabbed = hit
                                    patternModel.moveControl(rollControls.laneKind,
                                        rollControls.laneController, hit, hit, lastLevel)
                                    return
                                }
                                patternModel.drawControl(rollControls.laneKind, rollControls.laneController,
                                                         lastTick, lastLevel, lastTick, lastLevel)
                            }
                            onPositionChanged: function(mouse) {
                                if (!pressed) return
                                if (rollControls.velocityLane) {
                                    if (mouse.buttons & Qt.LeftButton) setVelocity(mouse.x, mouse.y)
                                    return
                                }
                                var tick = tickAt(mouse.x)
                                var level = levelAt(mouse.y)
                                if (erasing) {
                                    erase(lastTick / 120 * rollArea.laneWidth - rollArea.scrollX,
                                          mouse.x)
                                } else if (grabbed >= 0) {
                                    if (patternModel.moveControl(rollControls.laneKind,
                                            rollControls.laneController, grabbed, tick, level))
                                        grabbed = tick
                                } else if (tick !== lastTick || level !== lastLevel) {
                                    patternModel.drawControl(rollControls.laneKind,
                                        rollControls.laneController, lastTick, lastLevel, tick, level)
                                }
                                lastTick = tick
                                lastLevel = level
                            }
                            onReleased: { grabbed = -1; erasing = false; songModel.endGesture() }
                            onCanceled: { grabbed = -1; erasing = false; songModel.endGesture() }
                        }
                    }
                }
            }
        }

        // The score: a fourth projection of the canonical pattern, drawn as
        // true staff notation. Read-only for v1; it observes the pattern.
        ScoreView {
            visible: root.showScore
            SplitView.fillWidth: root.view === "SCORE"
            SplitView.preferredWidth: 420
            SplitView.minimumWidth: 300
        }
    }
    }
}
