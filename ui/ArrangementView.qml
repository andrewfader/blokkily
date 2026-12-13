import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The song timeline: one lane per mixer track, one cell per bar. A long song
// keeps every bar wide enough to read and to hit: the lanes scroll sideways
// (Shift+wheel, or the bar under them) and Ctrl+wheel or the zoom chips
// widen the bars, while the lane names stay where they are. The names' column
// is as wide as its right edge was dragged (features/track_list.feature).
// Clicking a cell places the pattern that is currently open, so
// arranging and editing are the same two clicks. Each bar is drawn as
// wide as it lasts (a 7/8 bar is 7/8 of a 4/4 one), from the song's bar
// layout, so the ruler, the clips and the tempo lane line up.
ColumnLayout {
    id: root
    // The gap between two bar cells, and the width a bar of the song gets:
    // its share of the room the lanes have once the gaps are taken out.
    readonly property real barGap: 2
    // The narrowest a bar is drawn at 1x: room for its number and a clip's
    // name, and a target a pointer can hit.
    readonly property real minimumBarWidth: 44
    // 1 shows the whole song when it fits; larger values widen every bar.
    property real zoom: 1
    // The track names' column: what the window remembers, or while its edge is
    // dragged the width under the pointer. Half the view is the most it takes,
    // so the bars are never squeezed out by it.
    property real storedHeaderWidth: defaultHeaderWidth
    readonly property real defaultHeaderWidth: 88
    readonly property real headerWidth: Math.max(64, Math.min(320, arrangeScroll.width / 2,
        headerSizer.sizing ? headerSizer.dragged : storedHeaderWidth))
    // The edge was let go at a width; 0 asks for the width it ships with.
    signal headerWidthPicked(real width)
    // The lanes' frame: the height the window remembers (0: every lane), and
    // the height its bottom edge was let go at (0: every lane again).
    property real storedLanesHeight: 0
    signal lanesHeightPicked(real height)
    onHeaderWidthChanged: Qt.callLater(root.keepScrollInside)
    function keepScrollInside() {
        arrangeScroll.contentX = Math.max(0, Math.min(arrangementRows.width - arrangeScroll.width,
                                                      arrangeScroll.contentX))
    }
    // A click on a track's name gives the list the keyboard: M then mutes that
    // track. The window takes it back at the next press anywhere, step moved or
    // note typed, so M goes on being a note everywhere else.
    property bool headerHasKeys: false
    readonly property real fitRoom: Math.max(1, arrangeScroll.width - headerWidth - barGap
                                                - Math.max(0, songModel.bars - 1) * barGap)
    readonly property real laneRoom:
        Math.max(fitRoom, songModel.bars * minimumBarWidth) * zoom
    function setZoom(next, anchorX) {
        var clamped = Math.max(1, Math.min(16, next))
        if (clamped === zoom) return
        // Keep the bar under the pointer (or the middle of the view) where it is.
        var at = anchorX === undefined ? arrangeScroll.width / 2 : anchorX
        var content = arrangeScroll.contentX + at
        var ratio = clamped / zoom
        zoom = clamped
        arrangeScroll.contentX = Math.max(0, Math.min(
            arrangementRows.width - arrangeScroll.width, content * ratio - at))
    }
    // The song's bars, read once for the whole view: every cell, ruler mark
    // and clip asks where its bar lies, and each read of songModel.barLayout
    // builds the layout of every bar of the song again.
    readonly property var layout: songModel.barLayout
    // Where bar `bar` starts in the scrolled content.
    function barX(bar) {
        var entry = root.layout[bar]
        if (entry === undefined) return 0
        return headerWidth + barGap + entry.x0 * laneRoom + bar * barGap
    }
    // Scrolls just enough to show bar `bar`.
    function reveal(bar) {
        var left = barX(bar)
        var right = left + barWidth(bar)
        var visibleLeft = arrangeScroll.contentX + headerWidth + barGap
        if (left < visibleLeft)
            arrangeScroll.contentX = Math.max(0, left - headerWidth - barGap)
        else if (right > arrangeScroll.contentX + arrangeScroll.width)
            arrangeScroll.contentX = Math.min(arrangementRows.width - arrangeScroll.width,
                                              right - arrangeScroll.width)
    }
    // A playing song is followed: the playhead's bar is kept in view. So is
    // a jump of the playhead (rewind, a seek to a bar) on a stopped song.
    Connections {
        target: transport
        function onChanged() { if (transport.playing) root.reveal(transport.bar) }
    }
    Connections {
        target: appController
        function onPlayheadJumped() { root.reveal(transport.bar) }
    }
    function barWidth(bar) {
        var entry = root.layout[bar]
        if (entry === undefined) return 1
        return Math.max(1, (entry.x1 - entry.x0) * laneRoom)
    }
    // A clip pressed and perhaps being dragged ({track, bar, startBar, bars,
    // dragging, x}), and the bar it would start at if let go now.
    property var grab: null
    property int dropStart: -1
    property int dropBars: 1
    property int clipDropTrack: -1
    // A clip was opened, placed, lengthened, moved or copied by the pointer:
    // the window chooses it, so Delete, Ctrl+C, Ctrl+D and the Alt arrows act
    // on it. A bar with no clip lets the choice go.
    signal clipChosen(int track, int bar)
    // What the keys and the pointer do on the lanes now, for the hint line:
    // what a click on a track's name gave M, else what a chosen clip
    // answers, else the gestures of the lanes. One list, so whatever shows
    // it says the same.
    readonly property var laneGestures: headerHasKeys ? trackKeys
        : songModel.chosenClip.track !== undefined ? chosenClipKeys : laneClicks
    readonly property var trackKeys: [
        { mods: "", act: "M", says: qsTr("mutes") },
        { mods: "", act: "S", says: qsTr("solos") },
        { mods: "", act: "A", says: qsTr("arms") },
        { mods: "", act: "↑/↓", says: qsTr("next track") },
        { mods: "", act: "F2", says: qsTr("renames") },
        { mods: "", act: qsTr("Esc"), says: qsTr("lets go") }]
    readonly property var chosenClipKeys: [
        { mods: "Ctrl", act: "D", says: qsTr("repeats") },
        { mods: "Ctrl", act: "E", says: qsTr("splits") },
        { mods: "Ctrl", act: "J", says: qsTr("joins") },
        { mods: "", act: qsTr("Del"), says: qsTr("removes") },
        { mods: "Alt", act: "←/→", says: qsTr("moves") },
        { mods: "", act: qsTr("Esc"), says: qsTr("lets go") }]
    readonly property var laneClicks: [
        { mods: "", act: Hints.click, says: qsTr("places pattern") },
        { mods: "Ctrl", act: Hints.click, says: qsTr("one stem") },
        { mods: "Shift", act: Hints.click, says: qsTr("lengthens") },
        { mods: "Alt", act: Hints.click, says: qsTr("moves here") },
        { mods: "", act: Hints.drag, says: qsTr("moves clip") },
        { mods: "Ctrl", act: Hints.drag, says: qsTr("copies clip") },
        { mods: "", act: Hints.rightClick, says: qsTr("removes") }]
    // The bar under x in the scrolled content (the rows' coordinates).
    function barAtX(x) {
        const count = songModel.bars
        if (count <= 0) return 0
        let low = 0, high = count - 1
        while (low < high) {
            const middle = Math.ceil((low + high) / 2)
            if (barX(middle) <= x) low = middle
            else high = middle - 1
        }
        return low
    }
    // A track header being dragged to a new place, and where it would land.
    property int dragTrack: -1
    property int dropTrack: -1
    // A track's row and the gap under it.
    readonly property real trackPitch: laneHeight + 2
    // A lane's height: 22, or taller when the frame's bottom edge was dragged
    // past every lane, the room shared out among them up to 96 each.
    readonly property real laneHeight: arrangementFrame.laneHeight
    // Where the keyboard goes back to after a click on the timeline.
    property Item focusHome: null
    // Naming and the context menus belong to the window, which owns them.
    signal renameRequested(string kind, int index, string name)
    signal patternMenuRequested(int index, string name)
    required property var pickTrack
    Layout.fillWidth: true
    spacing: 6

    RowLayout {
        Layout.fillWidth: true; spacing: 6
        SectionLabel { text: qsTr("ARRANGEMENT") }
        Chip { objectName: "arrangeZoomOut"; hint: qsTr("Zoom the arrangement out"); text: "-"; implicitWidth: 24; implicitHeight: 22
            accessibleLabel: "Zoom the arrangement out"
            enabled: root.zoom > 1
            onClicked: root.setZoom(root.zoom / 1.5) }
        Chip { objectName: "arrangeZoomIn"; hint: qsTr("Zoom the arrangement in"); text: "+"; implicitWidth: 24; implicitHeight: 22
            accessibleLabel: "Zoom the arrangement in"
            enabled: root.zoom < 16
            onClicked: root.setZoom(root.zoom * 1.5) }
        Item { Layout.fillWidth: true; Layout.minimumWidth: 0 }
        // The song's patterns: its sections, each holding a part for every
        // stem. However many there are, the strip takes only the room its
        // chips need and scrolls beyond that, keeping the open one in view, so
        // a long list never widens the editor column.
        ListView {
            id: patternStrip
            objectName: "patternStrip"
            orientation: ListView.Horizontal
            spacing: 6
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            implicitHeight: 26
            Layout.fillWidth: true
            Layout.preferredWidth: contentWidth
            Layout.maximumWidth: contentWidth
            Layout.minimumWidth: Math.min(contentWidth, 120)
            // A looped pass's take is placed by its clip, not offered here.
            model: songModel.sections.filter(section => !section.take)
            delegate: Chip {
                required property var modelData
                objectName: "patternChip" + modelData.index
                text: modelData.name
                // Long pattern names ellipsis rather than stretch the strip.
                width: Math.min(implicitWidth, 160)
                on: modelData.current
                onClicked: songModel.selectSection(modelData.index)
                onDoubleClicked: root.renameRequested("PATTERN", modelData.index,
                                                      modelData.name)
                onRightClicked: {
                    root.patternMenuRequested(modelData.index, modelData.name)
                }
            }
            function showCurrent() {
                if (songModel.currentSection >= 0 && songModel.currentSection < count)
                    positionViewAtIndex(songModel.currentSection, ListView.Contain)
            }
            onCountChanged: Qt.callLater(showCurrent)
            onWidthChanged: Qt.callLater(showCurrent)
            Connections {
                target: songModel
                function onSongChanged() { Qt.callLater(patternStrip.showCurrent) }
            }
        }
        // A new pattern is as long as the bar the playhead is in.
        Chip { objectName: "addPatternButton"; hint: qsTr("New pattern, as long as the bar under the playhead"); text: qsTr("+PAT"); accent: Theme.blue
            onClicked: songModel.addPattern(transport.bar) }
        // A variation starts as a copy of what is open.
        Chip { objectName: "duplicatePatternButton"; hint: qsTr("Duplicate the open pattern as a variation"); text: qsTr("DUP"); accent: Theme.blue
            onClicked: songModel.duplicatePattern() }
        Chip { objectName: "addTrackButton"; hint: qsTr("New instrument track (Ctrl+T)"); text: qsTr("+TRK"); accent: Theme.blue
            onClicked: appController.addTrack() }
        Chip { objectName: "addAudioButton"; hint: qsTr("Import an audio file onto a new track"); text: qsTr("+AUD"); accent: Theme.amber
            onClicked: audioClipLane.importToNewTrack() }
    }

    // LOOP / IN / OUT sit on the arrangement, on their own row so they
    // never pinch the pattern chips the launcher and the song share.
    LoopControls { objectName: "loopControls" }

    Rectangle {
        id: arrangementFrame
        objectName: "arrangement"
        GestureHints { title: qsTr("ARRANGEMENT"); gestures: root.laneGestures }
        Layout.fillWidth: true
        // One lane per track plus the frame, so the timeline
        // takes only the room it needs and the editors keep
        // the rest of the window.
        // The edge under it sizes it (features/track_list.feature): shorter
        // than its lanes, they scroll up and down under the wheel.
        readonly property real hBar: arrangeScroll.contentWidth > arrangeScroll.width + 1 ? 8 : 0
        readonly property int lanes: Math.max(1, songModel.trackCount)
        // Every lane at 22 px, and at the most each takes.
        readonly property real naturalHeight: 28 + 42 + lanes * 24 + 52 + hBar
        readonly property real mostHeight: naturalHeight + lanes * (96 - 22)
        // The ruler, the tempo lane and a lane at least.
        readonly property real leastHeight: Math.min(naturalHeight, 28 + 42 + 24 + 10 + hBar)
        readonly property real picked: lanesSizer.sizing ? lanesSizer.dragged : root.storedLanesHeight
        readonly property real shownHeight: picked > 0
            ? Math.max(leastHeight, Math.min(mostHeight, picked)) : naturalHeight
        // Taller than every lane: the lanes share the room. Shorter: they
        // keep 22 px and scroll.
        readonly property real laneHeight: shownHeight > naturalHeight
            ? 22 + (shownHeight - naturalHeight) / lanes : 22
        // As tall as every lane at the height they are drawn.
        readonly property real fullHeight: naturalHeight + lanes * (laneHeight - 22)
        Layout.preferredHeight: shownHeight
        radius: 6; color: Theme.panel; border.color: Theme.line; clip: true

        Flickable {
            id: arrangeScroll
            objectName: "arrangeScroll"
            anchors.fill: parent; anchors.margins: 5
            clip: true
            // Scrolled by the bar and the wheel only: a drag belongs to the
            // clips, the tempo points and the automation under it.
            interactive: false
            contentWidth: arrangementRows.width
            contentHeight: arrangementRows.height
            boundsBehavior: Flickable.StopAtBounds
            readonly property bool tallerThanView: contentHeight > height + 0.5
            onTallerThanViewChanged: if (!tallerThanView) contentY = 0
            onHeightChanged: contentY = Math.max(0, Math.min(contentY, contentHeight - height))
            ScrollBar.vertical: ScrollBar {
                objectName: "arrangeVScrollBar"
                policy: arrangeScroll.tallerThanView ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                width: 6
            }
            // The plain wheel scrolls the lanes up and down when the frame
            // was sized shorter than them, and otherwise is the column's.
            WheelHandler {
                objectName: "arrangeVWheel"
                enabled: arrangeScroll.tallerThanView
                acceptedModifiers: Qt.NoModifier
                onWheel: function(event) {
                    arrangeScroll.contentY = Math.max(0, Math.min(
                        arrangeScroll.contentHeight - arrangeScroll.height,
                        arrangeScroll.contentY - event.angleDelta.y))
                }
            }
            ScrollBar.horizontal: ScrollBar {
                objectName: "arrangeScrollBar"
                policy: arrangeScroll.contentWidth > arrangeScroll.width + 1
                        ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                height: 6
            }
            WheelHandler {
                objectName: "arrangeZoomWheel"
                acceptedModifiers: Qt.ControlModifier
                onWheel: function(event) {
                    var delta = event.angleDelta.y !== 0 ? event.angleDelta.y
                                                         : event.angleDelta.x
                    if (delta === 0) return
                    root.setZoom(root.zoom * Math.pow(1.25, delta / 120),
                                 event.x - arrangeScroll.contentX)
                }
            }
            WheelHandler {
                objectName: "arrangeScrollWheel"
                acceptedModifiers: Qt.ShiftModifier
                onWheel: function(event) {
                    var delta = event.angleDelta.x !== 0 ? event.angleDelta.x
                                                         : event.angleDelta.y
                    arrangeScroll.contentX = Math.max(0, Math.min(
                        arrangementRows.width - arrangeScroll.width,
                        arrangeScroll.contentX - delta))
                }
            }

        // The playhead where it is in its bar, over every lane: the bar it
        // is in is lit too, but on a long bar or zoomed in that says little.
        Rectangle {
            id: arrangePlayhead
            objectName: "arrangePlayhead"
            z: 10
            readonly property var entry: root.layout[transport.bar]
            readonly property real into: entry === undefined || entry.ticks <= 0 ? 0
                : Math.max(0, Math.min(1, (transport.tick - entry.start) / entry.ticks))
            visible: entry !== undefined
            x: root.barX(transport.bar) + into * root.barWidth(transport.bar) - width / 2
            y: 0
            width: 2; height: arrangementRows.height
            color: Theme.acid
            opacity: transport.playing ? 0.9 : 0.6
        }

        ColumnLayout {
            id: arrangementRows
            objectName: "arrangementRows"
            width: root.headerWidth + root.barGap + root.laneRoom
                   + Math.max(0, songModel.bars - 1) * root.barGap
            // As tall as every lane: the frame shows them all, or scrolls.
            height: arrangementFrame.fullHeight - 10 - arrangementFrame.hBar
            spacing: 2

            // A ruler over the bars, so the playhead is something
            // the producer can put rather than only watch.
            RowLayout {
                objectName: "arrangeRuler"
                Layout.fillWidth: true
                Layout.preferredHeight: 14
                spacing: 2
                GestureHints {
                    title: qsTr("RULER")
                    gestures: [{ mods: "", act: Hints.click, says: qsTr("locates") },
                               { mods: "Shift", act: Hints.click, says: qsTr("sets IN") },
                               { mods: "Ctrl", act: Hints.click, says: qsTr("sets OUT") },
                               { mods: "", act: Hints.rightClick, says: qsTr("meter") }]
                }
                Rectangle { Layout.preferredWidth: root.headerWidth; Layout.preferredHeight: 14
                    color: Theme.panel; z: 2
                    transform: Translate { x: arrangeScroll.contentX } }
                Repeater {
                    model: songModel.bars
                    Rectangle {
                        id: rulerCell
                        required property int index
                        readonly property var entry: root.layout[index]
                        // A bar whose meter differs from the one before it
                        // says so; the rest only carry their number.
                        readonly property bool meterChanges: entry !== undefined && (index === 0
                            || root.layout[index - 1] === undefined
                            || root.layout[index - 1].numerator !== entry.numerator
                            || root.layout[index - 1].denominator !== entry.denominator)
                        objectName: "rulerBar" + index
                        readonly property bool inLoop: songModel.loopEnabled
                            && index >= songModel.loopStartBar
                            && index < songModel.loopEndBar
                        Layout.preferredWidth: root.barWidth(index)
                        Layout.preferredHeight: 14
                        radius: 2
                        color: transport.bar === index ? Theme.acid
                               : (inLoop ? Theme.loopRegion : "transparent")
                        Label {
                            anchors.left: parent.left; anchors.leftMargin: 3
                            anchors.verticalCenter: parent.verticalCenter
                            text: (rulerCell.index + 1).toString()
                            color: transport.bar === rulerCell.index ? Theme.onAccent : Theme.muted
                            font.pixelSize: 9; font.bold: true
                            font.family: Theme.mono
                        }
                        Label {
                            objectName: "rulerMeter" + rulerCell.index
                            visible: rulerCell.meterChanges && rulerCell.width > 40
                            anchors.right: parent.right; anchors.rightMargin: 3
                            anchors.verticalCenter: parent.verticalCenter
                            text: rulerCell.entry !== undefined
                                  ? rulerCell.entry.numerator + "/" + rulerCell.entry.denominator : ""
                            color: transport.bar === rulerCell.index ? Theme.onAccent : Theme.amber
                            font.pixelSize: 9; font.bold: true
                            font.family: Theme.mono
                        }
                        // A click puts the playhead on the bar; the right
                        // button offers the meters the bar can take.
                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            cursorShape: Qt.PointingHandCursor
                            onClicked: function(mouse) {
                                root.focusHome.forceActiveFocus()
                                if (mouse.button === Qt.RightButton) {
                                    meterMenu.bar = rulerCell.index
                                    meterMenu.popup(rulerCell, 0, rulerCell.height)
                                    return
                                }
                                if (mouse.modifiers & Qt.ShiftModifier) {
                                    songModel.setLoopStartBar(rulerCell.index)
                                    return
                                }
                                if (mouse.modifiers & Qt.ControlModifier) {
                                    songModel.setLoopEndBar(rulerCell.index)
                                    return
                                }
                                appController.seekToBar(rulerCell.index)
                            }
                        }
                    }
                }
            }

            // The tempo map, over the same bars as the ruler.
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                spacing: 2
                Rectangle {
                    Layout.preferredWidth: root.headerWidth; Layout.preferredHeight: 40
                    // The lane names stay put while the bars scroll under them.
                    z: 2; transform: Translate { x: arrangeScroll.contentX }
                    radius: 3; color: Theme.panel; border.color: Theme.line
                    Column {
                        anchors.centerIn: parent
                        Label { anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("TEMPO"); color: Theme.muted
                            font.pixelSize: 8; font.bold: true; font.letterSpacing: 0.6 }
                        Label { anchors.horizontalCenter: parent.horizontalCenter
                            objectName: "laneTempoReadout"
                            text: transport.bpm.toFixed(1); color: Theme.amber
                            font.pixelSize: 10; font.bold: true; font.family: Theme.mono }
                    }
                }
                TempoLane {
                    objectName: "tempoLane"
                    GestureHints {
                        title: qsTr("TEMPO")
                        gestures: [{ mods: "", act: Hints.doubleClick, says: qsTr("adds point") },
                                   { mods: "", act: qsTr("drag a point"), says: qsTr("sets tempo") },
                                   { mods: "Shift", act: Hints.drag, says: qsTr("fine") },
                                   { mods: "", act: Hints.rightClick, says: qsTr("removes point") }]
                    }
                    viewport: arrangeScroll
                    Layout.preferredWidth: root.laneRoom + Math.max(0, songModel.bars - 1) * root.barGap
                    Layout.preferredHeight: 40
                    spacing: root.barGap
                }
            }

            // One row per track, counted rather than listed: the track list
            // is a new value after every change of the song, and rows built
            // from it would be thrown away and remade by any click that
            // selects a track, taking the click's second half with them.
            Repeater {
                model: songModel.trackCount
                RowLayout {
                    required property int index
                    // Named so the bar cells below do not have
                    // to reach through their own delegate scope.
                    readonly property var track: songModel.tracks[index] !== undefined
                                                 ? songModel.tracks[index] : ({})
                    readonly property int trackIndex: index
                    // The row's cells, read once for the row. A cell that read
                    // songModel.lanes itself would rebuild every lane of the
                    // song for each bar of each track, which on a long song
                    // left a gigabyte of garbage behind every mixer move.
                    readonly property var lane: songModel.lanes[index] !== undefined
                                                ? songModel.lanes[index] : []
                    objectName: "arrangeRow" + index
                    Layout.fillWidth: true
                    Layout.preferredHeight: root.laneHeight
                    spacing: 2

                    Rectangle {
                        Layout.preferredWidth: root.headerWidth; Layout.preferredHeight: root.laneHeight
                        z: 2; transform: Translate { x: arrangeScroll.contentX }
                        radius: 3
                        color: track.selected ? Theme.raised : Theme.panel
                        border.color: track.selected ? Theme.acid : Theme.line
                        // Thicker while a click on its name has given it M, S, A and F2.
                        border.width: track.selected && root.headerHasKeys ? 2 : 1
                        objectName: "trackHeader" + trackIndex
                        GestureHints {
                            title: qsTr("TRACK")
                            gestures: [{ mods: "", act: Hints.click, says: qsTr("selects") },
                                       { mods: "", act: Hints.doubleClick, says: qsTr("renames") },
                                       { mods: "", act: Hints.drag, says: qsTr("reorders") },
                                       { mods: "", act: Hints.rightClick, says: qsTr("menu") }]
                        }
                        // The track's colour, down the header's leading edge.
                        Rectangle {
                            objectName: "trackColour" + trackIndex
                            visible: track.colour !== undefined && track.colour !== ""
                            width: 3; radius: 1.5
                            anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: 2 }
                            color: Theme.trackColour(track.colour)
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            x: 3
                            width: Math.max(0, trackFlags.x - x - 2)
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            text: track.name
                            color: track.audible ? Theme.ink : Theme.muted
                            font.pixelSize: 9; font.bold: true
                            font.letterSpacing: 0.6
                        }
                        // Solo and record-arm indicators sit beside the mute button.
                        Row {
                            id: trackFlags
                            objectName: "trackFlags" + trackIndex
                            anchors.right: trackMute.left; anchors.rightMargin: 2
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 1
                            Repeater {
                                model: [{ on: track.solo === true, letter: "S", tone: Theme.blue },
                                        { on: track.armed === true, letter: "R", tone: Theme.record }]
                                Rectangle {
                                    required property var modelData
                                    visible: modelData.on
                                    width: 10; height: 12; radius: 2
                                    color: modelData.tone
                                    Label {
                                        anchors.centerIn: parent
                                        text: parent.modelData.letter
                                        color: Theme.onAccent
                                        font.pixelSize: 8; font.bold: true
                                    }
                                }
                            }
                        }
                        // Click selects, double-click names,
                        // the right button offers the rest.
                        // Where a header dragged up or down will land: a
                        // line along the edge of the track it goes before
                        // or after.
                        Rectangle {
                            objectName: "trackDropMark" + trackIndex
                            visible: root.dropTrack === trackIndex && root.dragTrack !== trackIndex
                            width: parent.width; height: 2; radius: 1
                            y: root.dropTrack > root.dragTrack ? parent.height - 1 : -1
                            color: Theme.acid
                        }
                        opacity: root.dragTrack === trackIndex ? 0.5 : 1
                        TrackNameMouseArea {
                            id: headerMouse
                            objectName: "trackHeaderMouse" + trackIndex
                            track: trackIndex
                            pickTrack: root.pickTrack
                            cursorShape: dragged ? Qt.ClosedHandCursor : Qt.PointingHandCursor
                            preventStealing: true
                            // Dragged up or down by more than a few pixels,
                            // the header moves its track to where it is let go.
                            property real pressY: 0
                            onPressed: function(mouse) { pressY = mouse.y; dragged = false }
                            onPositionChanged: function(mouse) {
                                if (!(pressedButtons & Qt.LeftButton)) return
                                if (!dragged && Math.abs(mouse.y - pressY) > 6) {
                                    dragged = true
                                    root.dragTrack = trackIndex
                                }
                                if (dragged)
                                    root.dropTrack = Math.max(0, Math.min(songModel.trackCount - 1,
                                        trackIndex + Math.round((mouse.y - pressY) / root.trackPitch)))
                            }
                            onReleased: {
                                if (!dragged) return
                                const from = trackIndex
                                const to = root.dropTrack
                                root.dragTrack = -1
                                root.dropTrack = -1
                                // After this press has finished with the row
                                // the move rebuilds.
                                if (to >= 0 && to !== from) Qt.callLater(songModel.moveTrack, from, to)
                            }
                            onCanceled: { dragged = false; root.dragTrack = -1; root.dropTrack = -1 }
                            onDoubleClicked: root.renameRequested("TRACK", trackIndex,
                                                                  songModel.trackNames[trackIndex])
                        }
                        Chip {
                            id: trackMute
                            objectName: "trackMute" + trackIndex
                            anchors.right: parent.right; anchors.rightMargin: 5
                            anchors.verticalCenter: parent.verticalCenter
                            width: 20; height: 18; labelPadding: 2
                            text: "M"; accent: Theme.amber; on: track.mute === true
                            accessibleLabel: qsTr("Mute %1").arg(track.name)
                            Accessible.checkable: true
                            Accessible.checked: on
                            onClicked: songModel.toggleMute(trackIndex)
                            onRightClicked: root.pickTrack(trackIndex, mapToItem(null, width / 2, height / 2))
                        }
                    }

                    Repeater {
                        model: songModel.bars
                        Rectangle {
                            required property int index
                            objectName: "clip" + trackIndex + "-" + index
                            // The bars and the lane are told of a change one
                            // after the other; a bar the lane has not caught
                            // up with yet is an empty bar.
                            readonly property var cell: lane[index] !== undefined ? lane[index] : ({})
                            property bool filled: cell.filled === true
                            // The stem's part of this pattern has nothing in
                            // it yet: an outline, still ready to play.
                            property bool hollow: filled && cell.empty
                            Layout.preferredWidth: root.barWidth(index)
                            Layout.preferredHeight: root.laneHeight
                            radius: 3
                            readonly property bool atPlayhead: transport.bar === index
                            // Where the clip being dragged would land.
                            Rectangle {
                                objectName: "clipDropMark" + trackIndex + "-" + index
                                z: 3
                                anchors.fill: parent
                                visible: root.clipDropTrack === trackIndex && root.dropStart >= 0
                                         && index >= root.dropStart && index < root.dropStart + root.dropBars
                                color: "transparent"; radius: 3
                                border.color: Theme.acid; border.width: 2
                            }
                            // The chosen clip, which the editing keys act on.
                            // Ink, inside the cell's own border, so it never
                            // reads as the playhead or a drop outline and
                            // leaves the playhead showing. Read from the song
                            // model alone: these delegates are rebuilt on
                            // every change to the song.
                            Rectangle {
                                objectName: "chosenClipMark" + trackIndex + "-" + index
                                z: 4
                                anchors.fill: parent; anchors.margins: 2
                                readonly property var chosen: songModel.chosenClip
                                visible: chosen.track === trackIndex
                                         && index >= chosen.startBar && index < chosen.startBar + chosen.bars
                                color: "transparent"; radius: 2
                                border.color: Theme.ink; border.width: 2
                            }
                            // Where a clip starts straight after another,
                            // a seam on the bar line: back-to-back clips of
                            // one pattern, a split or a Ctrl+D run, read as
                            // two rather than one.
                            Rectangle {
                                objectName: "clipSeam" + trackIndex + "-" + index
                                z: 2
                                visible: parent.filled && parent.cell.start && index > 0
                                         && lane[index - 1] !== undefined && lane[index - 1].filled
                                anchors.left: parent.left
                                anchors.top: parent.top; anchors.bottom: parent.bottom
                                width: 2
                                color: Theme.well
                            }
                            readonly property color tone: Theme.trackColour(track.colour)
                            color: hollow ? Theme.hollow
                                 : filled ? (track.audible ? tone : Theme.line)
                                          : (index % 4 === 0 ? Theme.cell : Theme.stripe)
                            border.color: atPlayhead ? Theme.acid
                                        : filled ? tone : Theme.gridline
                            border.width: atPlayhead ? 2 : 1
                            Label {
                                anchors.centerIn: parent
                                visible: parent.filled
                                // The clip is named where it
                                // starts; its repeats carry on.
                                // A take reads TAKE beside its n/N badge;
                                // its section's full name is too long here.
                                text: !parent.cell.start ? "·"
                                      : parent.cell.take === true && takeBadge.visible ? "TAKE"
                                      : parent.cell.name
                                color: parent.hollow ? Theme.muted : Theme.onAccent
                                font.pixelSize: 9; font.bold: true
                                elide: Text.ElideRight
                                width: parent.width - 6 - (takeBadge.visible ? takeBadge.width + 2 : 0)
                                horizontalAlignment: Text.AlignHCenter
                            }
                            // A take with others under it: which of them
                            // plays, and a press plays the next.
                            Rectangle {
                                id: takeBadge
                                objectName: "midiTakeBadge" + trackIndex + "-" + index
                                z: 2
                                visible: parent.filled && parent.cell.take === true && parent.cell.start
                                         && parent.cell.takeCount > 1
                                anchors.right: parent.right; anchors.rightMargin: 2
                                anchors.verticalCenter: parent.verticalCenter
                                width: takeText.implicitWidth + 8; height: 16; radius: 2
                                color: Theme.record
                                Label {
                                    id: takeText
                                    anchors.centerIn: parent
                                    text: parent.visible ? parent.parent.cell.takeIndex + "/" + parent.parent.cell.takeCount : ""
                                    color: Theme.onAccent; font.pixelSize: 8; font.bold: true
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onPressed: function(mouse) {
                                        mouse.accepted = true
                                        const clip = takeBadge.parent.cell.clip
                                        songModel.chooseMidiTake(songModel.nextMidiTake(clip))
                                    }
                                }
                                Accessible.role: Accessible.Button
                                Accessible.name: "Play the next take"
                            }
                            MouseArea {
                                anchors.fill: parent
                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                cursorShape: Qt.PointingHandCursor
                                // onPressed rather than onClicked: a synthetic
                                // right-button event reaches the press handler
                                // even when the composed click does not.
                                // A plain press on a clip waits for its
                                // release: let go where it was it opens the
                                // clip, dragged along the lane it moves it,
                                // and dragged with Ctrl held it copies it.
                                onPositionChanged: function(mouse) {
                                    if (root.grab === null || root.grab.track !== trackIndex) return
                                    const at = mapToItem(arrangementRows, mouse.x, mouse.y)
                                    if (!root.grab.dragging && Math.abs(at.x - root.grab.x) < 6) return
                                    const hover = root.barAtX(at.x)
                                    const grab = root.grab
                                    grab.dragging = true
                                    root.dropBars = grab.bars
                                    root.clipDropTrack = grab.track
                                    root.dropStart = Math.max(0, grab.startBar + hover - grab.bar)
                                }
                                onReleased: function(mouse) {
                                    const grab = root.grab
                                    if (grab === null || grab.track !== trackIndex) return
                                    root.grab = null
                                    const to = root.dropStart
                                    root.dropStart = -1
                                    root.clipDropTrack = -1
                                    const model = songModel
                                    const controller = appController
                                    const view = root
                                    // After this press has finished with the
                                    // row each of these rebuilds.
                                    if (grab.dragging) {
                                        if (to >= 0 && to !== grab.startBar)
                                            Qt.callLater(function() {
                                                model.selectTrack(grab.track)
                                                const copied = (mouse.modifiers & Qt.ControlModifier)
                                                    ? model.copyClip(grab.track, grab.bar, to)
                                                    : model.moveClip(grab.track, grab.bar, to)
                                                if (copied) view.clipChosen(grab.track, to)
                                            })
                                        return
                                    }
                                    // Opening a clip puts its pattern in
                                    // every editor and puts the playhead
                                    // where that clip starts sounding.
                                    Qt.callLater(function() {
                                        model.selectTrack(grab.track)
                                        model.openClip(grab.track, grab.bar)
                                        controller.seekToBar(grab.bar)
                                        view.clipChosen(grab.track, grab.bar)
                                    })
                                }
                                onCanceled: { root.grab = null; root.dropStart = -1; root.clipDropTrack = -1 }
                                onPressed: function(mouse) {
                                    root.focusHome.forceActiveFocus()
                                    // Selecting the track changes the song, and
                                    // every change rebuilds these rows, so this
                                    // delegate is gone after the first call:
                                    // read what the press needs beforehand.
                                    const model = songModel
                                    const controller = appController
                                    const track = trackIndex
                                    const bar = index
                                    const filled = parent.filled
                                    const cell = parent.cell
                                    const lane = model.lanes[track]
                                    const playhead = transport.bar
                                    const view = root
                                    mouse.accepted = true
                                    // A plain press on a clip: held until it
                                    // is let go or dragged.
                                    if (mouse.button === Qt.LeftButton && filled && cell
                                        && !(mouse.modifiers & (Qt.ShiftModifier | Qt.AltModifier))) {
                                        let bars = 0
                                        for (let b = cell.startBar; lane[b] !== undefined && lane[b].filled
                                             && lane[b].startBar === cell.startBar; ++b) ++bars
                                        root.grab = { track: track, bar: bar, startBar: cell.startBar,
                                                      bars: Math.max(1, bars), dragging: false,
                                                      x: mapToItem(arrangementRows, mouse.x, mouse.y).x }
                                        return
                                    }
                                    model.selectTrack(track)
                                    if (mouse.button === Qt.RightButton) {
                                        // The right button takes a clip away;
                                        // the left button never does.
                                        model.removeClip(track, bar)
                                        return
                                    }
                                    // Shift+click sets how many bars the clip
                                    // runs: on a filled cell it ends there; on
                                    // an empty cell it extends the earlier clip.
                                    if (mouse.modifiers & Qt.ShiftModifier) {
                                        if (filled && cell && cell.startBar >= 0) {
                                            model.extendClipToBar(track, cell.startBar, bar)
                                        } else {
                                            for (var b = bar - 1; b >= 0; --b) {
                                                var earlier = lane[b]
                                                if (earlier !== undefined
                                                    && earlier.filled) {
                                                    model.extendClipToBar(
                                                        track, earlier.startBar, bar)
                                                    break
                                                }
                                            }
                                        }
                                    } else if ((mouse.modifiers & Qt.AltModifier) && !filled) {
                                        // Alt+click on an empty bar moves the
                                        // clip the playhead is sitting in on
                                        // this track; with no clip there it
                                        // moves nothing, and places nothing.
                                        model.moveClip(track, playhead, bar)
                                    } else if (filled) {
                                        // Opening a clip puts its pattern in
                                        // every editor and puts the playhead
                                        // where that clip starts sounding.
                                        model.openClip(track, bar)
                                        controller.seekToBar(bar)
                                    } else if (mouse.modifiers & Qt.ControlModifier) {
                                        // This stem alone plays its part here.
                                        model.placeClip(track, bar)
                                    } else {
                                        // The open pattern, every stem's part.
                                        model.placeSection(bar)
                                    }
                                    // The clip this press placed, lengthened
                                    // or moved is chosen, so Delete and Ctrl+D
                                    // act on it next rather than on a clip
                                    // chosen before; a press that shaped
                                    // nothing lets go.
                                    view.clipChosen(track, bar)
                                }
                            }
                        }
                    }
                }
            }

            // The selected track's automation, over the same bars (item 3.1).
            RowLayout {
                objectName: "automationRow"
                Layout.fillWidth: true
                Layout.preferredHeight: 48
                spacing: 2
                Rectangle {
                    objectName: "automationHeader"
                    Layout.preferredWidth: root.headerWidth; Layout.preferredHeight: 48
                    GestureHints {
                        title: qsTr("AUTOMATION")
                        gestures: [{ mods: "", act: Hints.click, says: qsTr("next lane") }]
                    }
                    z: 2; transform: Translate { x: arrangeScroll.contentX }
                    radius: 3; color: Theme.panel; border.color: Theme.line
                    readonly property var lanes: songModel.automationLanes
                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 6
                        spacing: 1
                        Label { width: parent.width; horizontalAlignment: Text.AlignHCenter
                            text: qsTr("AUTO"); color: Theme.muted
                            font.pixelSize: 8; font.bold: true; font.letterSpacing: 0.6 }
                        Label { width: parent.width; horizontalAlignment: Text.AlignHCenter
                            objectName: "automationLaneName"
                            elide: Text.ElideRight
                            text: songModel.selectedLane >= 0
                                  && songModel.automationLanes[songModel.selectedLane] !== undefined
                                  ? songModel.automationLanes[songModel.selectedLane].name : "—"
                            color: Theme.record
                            font.pixelSize: 10; font.bold: true; font.family: Theme.mono }
                        Label { width: parent.width; horizontalAlignment: Text.AlignHCenter
                            text: songModel.automationLanes.length > 1
                                  ? (songModel.selectedLane + 1) + "/" + songModel.automationLanes.length
                                  : ""
                            color: Theme.muted; font.pixelSize: 8 }
                    }
                    // A click shows the track's next lane.
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            var count = songModel.automationLanes.length
                            if (count > 0) songModel.selectLane((songModel.selectedLane + 1) % count)
                        }
                    }
                }
                AutomationLane {
                    objectName: "automationLane"
                    GestureHints {
                        title: qsTr("AUTOMATION")
                        gestures: [{ mods: "", act: Hints.doubleClick, says: qsTr("adds point") },
                                   { mods: "", act: qsTr("drag a point"), says: qsTr("moves it") },
                                   { mods: "", act: Hints.rightClick, says: qsTr("removes point") }]
                    }
                    viewport: arrangeScroll
                    Layout.preferredWidth: root.laneRoom + Math.max(0, songModel.bars - 1) * root.barGap
                    Layout.preferredHeight: 48
                    spacing: root.barGap
                }
            }
        }
        AudioClipLane {
            id: audioClipLane
            anchors.fill: arrangementRows
            rows: arrangementRows
            cellsX: root.headerWidth + root.barGap
            rowPitch: root.trackPitch
        }
        }

        // The names' column's right edge, over the gap before the bars so a
        // press on a bar stays the bar's. It sits outside the scrolled content,
        // where the column stays while the bars scroll under it.
        MouseArea {
            id: headerSizer
            objectName: "trackListSizer"
            x: arrangeScroll.x + root.headerWidth + root.barGap - width
            y: arrangeScroll.y
            z: 20
            width: 6
            height: arrangeScroll.height - (arrangeScroll.contentWidth > arrangeScroll.width + 1 ? 8 : 0)
            hoverEnabled: true
            preventStealing: true
            cursorShape: Qt.SizeHorCursor
            property bool sizing: false
            property real dragged: 0
            property real pressX: 0
            property real pressWidth: 0
            // Measured from the frame: this edge moves with what it sizes.
            function pointerX(mouse) { return mapToItem(parent, mouse.x, 0).x }
            onPressed: function(mouse) {
                pressX = pointerX(mouse)
                pressWidth = root.headerWidth
                dragged = pressWidth
                sizing = true
            }
            onPositionChanged: function(mouse) {
                if (sizing) dragged = pressWidth + pointerX(mouse) - pressX
            }
            onReleased: {
                const moved = dragged !== pressWidth
                const width = Math.round(root.headerWidth)
                sizing = false
                if (moved) root.headerWidthPicked(width)
            }
            onCanceled: sizing = false
            onDoubleClicked: root.headerWidthPicked(0)
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 2; height: parent.height
                color: Theme.acid
                opacity: headerSizer.sizing ? 0.8 : headerSizer.containsMouse ? 0.45 : 0
            }
            Accessible.role: Accessible.Separator
            Accessible.name: "Size the track list"
        }

        // The frame's bottom edge: dragged up, the lanes scroll in a shorter
        // frame; down, they grow taller; a double-click gives back 22 px lanes. It lies
        // over the frame's bottom margin, so it takes no room of its own.
        Item {
            id: lanesEdge
            objectName: "arrangeLanesSizer"
            anchors.left: parent.left; anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 6
            z: 21
            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width; height: 2
                color: Theme.acid
                opacity: lanesSizer.pressed ? 1 : lanesSizer.containsMouse ? 0.7 : 0
            }
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom; anchors.bottomMargin: 1
                width: 44; height: 3; radius: 1.5
                color: lanesSizer.pressed || lanesSizer.containsMouse ? Theme.acid : Theme.muted
                opacity: lanesSizer.pressed ? 1 : lanesSizer.containsMouse ? 0.9 : 0.5
            }
            MouseArea {
                id: lanesSizer
                objectName: "arrangeLanesSizeArea"
                anchors.fill: parent
                anchors.topMargin: -2; anchors.bottomMargin: -2
                hoverEnabled: true
                preventStealing: true
                cursorShape: Qt.SizeVerCursor
                property bool sizing: false
                property bool moved: false
                property real dragged: 0
                property real pressY: 0
                property real pressHeight: 0
                onPressed: function(mouse) {
                    pressY = mapToItem(root, mouse.x, mouse.y).y
                    pressHeight = arrangementFrame.height
                    dragged = pressHeight
                    moved = false
                    sizing = true
                }
                onPositionChanged: function(mouse) {
                    if (!sizing) return
                    const delta = mapToItem(root, mouse.x, mouse.y).y - pressY
                    moved = moved || Math.abs(delta) >= 2
                    if (moved) dragged = Math.max(arrangementFrame.leastHeight,
                                                  Math.min(arrangementFrame.mostHeight, pressHeight + delta))
                }
                onReleased: {
                    const height = arrangementFrame.height
                    sizing = false
                    if (moved) root.lanesHeightPicked(Math.abs(height - arrangementFrame.naturalHeight) < 0.5
                                                      ? 0 : Math.round(height))
                }
                onCanceled: sizing = false
                onDoubleClicked: root.lanesHeightPicked(0)
            }
            Accessible.role: Accessible.Separator
            Accessible.name: "Size the arrangement's lanes"
        }

    }

    MeterMenu {
        id: meterMenu
        objectName: "meterMenu"
    }
}
