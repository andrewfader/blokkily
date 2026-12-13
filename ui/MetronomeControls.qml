import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The metronome in the transport (item 3.7): the click on or off and the bars
// of count-in a recording starts with, over the click's level. The settings
// are the song's; the click follows its tempo and meter maps. The count-in
// chip lights while a count-in is playing. Stacked in two rows, so the
// transport keeps the room it had.
ColumnLayout {
    id: root
    spacing: 2

    RowLayout {
        spacing: 4
        Chip {
            objectName: "clickButton"; hint: qsTr("Metronome click while playing and recording")
            text: qsTr("CLICK")
            // Wide enough to render "CLICK" / "NO CI" without eliding at
            // the standard UI font size; the surrounding transport row
            // lives with this width in pixels.
            implicitWidth: 56; implicitHeight: 22
            on: songModel.metronomeOn
            onClicked: songModel.toggleMetronome()
        }
        // A click steps the count-in up, a right click steps it down; it
        // wraps round from 4 bars to none.
        Chip {
            objectName: "countInButton"; hint: qsTr("Count-in bars before recording. Click: more, right-click: fewer")
            text: songModel.countInBars === 0 ? qsTr("NO CI") : qsTr("CI ") + songModel.countInBars
            implicitWidth: 56; implicitHeight: 22
            accent: Theme.record
            on: appController.countingIn
            onClicked: songModel.cycleCountIn(1)
            onRightClicked: songModel.cycleCountIn(-1)
        }
    }
    RowLayout {
        spacing: 2
        DialSlider {
            objectName: "clickLevel"
            Layout.preferredWidth: 64; implicitHeight: 14
            padding: 0
            from: -60; to: 6; stepSize: 0.5
            // A double-click puts the click back at the level it ships with,
            // MetronomeSettings' level_db; the dials gate holds the two equal.
            defaultValue: -6
            value: songModel.metronomeLevelDb
            accent: Theme.acid
            lit: songModel.metronomeOn
            handleSize: 10; grooveThickness: 3
            hint: qsTr("Click level %1 dB").arg(songModel.metronomeLevelDb.toFixed(1))
            label: qsTr("CLICK LEVEL")
            readout: clickLevelReadout.text + " dB"
            onAdjusted: function(v) { songModel.setMetronomeLevelDb(v) }
        }
        Label {
            id: clickLevelReadout
            objectName: "clickLevelReadout"
            Layout.preferredWidth: 26
            horizontalAlignment: Text.AlignRight
            text: (songModel.metronomeLevelDb > 0 ? "+" : "") + songModel.metronomeLevelDb.toFixed(1)
            color: Theme.muted; font.family: Theme.mono; font.pixelSize: 9; font.bold: true
        }
    }
}
