import QtQuick

// A row of steps painted with the pointer, the way a drum machine's channel
// rack is painted (features/step_painting.feature). The press decides the
// stroke: on a dark step it lights, on a lit one it clears, and the right
// button always clears. Every step the pointer then crosses takes that state,
// and one already in it is left alone. The stroke is one step of history,
// and only the first step it lights is heard, so a long stroke does not
// stutter.
//
// It lies over the cells of one or more rows, which share their columns.
// The pointer is turned into a row and a step from the rows' own arithmetic
// rather than from the cell under it: the cells are built only around the
// view, and they, and the rows, are rebuilt as the song changes under a
// stroke.
MouseArea {
    id: area
    // The columns underneath: how many steps, how far apart, and how far
    // they are scrolled.
    required property int count
    required property real stride
    required property real scrollX
    // Which row a press at `y` lands on, -1 for none; a stroke keeps its row.
    property var rowAt: function(y) { return 0 }
    // Reads and writes one step of a row. write answers whether it changed.
    property var isLit: function(row, step) { return false }
    property var write: function(row, step, on) { return false }
    // Where the keyboard goes back to after a press.
    property Item focusHome: null
    // A left press with Ctrl or Shift starts no stroke: the rows say what it
    // means. The right button erases whatever is held with it.
    signal modifiedPress(int row, int step, int modifiers)

    acceptedButtons: Qt.LeftButton | Qt.RightButton
    // A drag paints its row; it never scrolls a list the rows lie in.
    preventStealing: true
    hoverEnabled: true
    cursorShape: Qt.PointingHandCursor

    readonly property bool painting: strokeRow >= 0
    property int strokeRow: -1
    // The pattern the stroke began on. The song can move on to another under
    // a held stroke (FOLLOW while playing); the stroke then ends rather than
    // carry its lighting or clearing into a pattern it never touched.
    property int strokeSection: -1
    property bool lighting: false
    property int lastStep: -1
    property bool heard: false

    // The step under `x`, held to the columns in view so a drag past the
    // edge paints only steps that can be seen.
    function stepAt(x) {
        const inView = Math.max(0, Math.min(width - 1, x))
        return Math.max(0, Math.min(count - 1, Math.floor((inView + scrollX) / stride)))
    }
    function paint(step) {
        if (!write(strokeRow, step, lighting) || !lighting || heard) return
        heard = true
        appController.auditionStep(step)
    }
    // Every step from the last one painted to `step`, so a quick drag that
    // skips over cells between two pointer moves still fills them.
    function paintTo(step) {
        const direction = step > lastStep ? 1 : -1
        for (let next = lastStep + direction; next !== step + direction; next += direction)
            paint(next)
        lastStep = step
    }
    function finish() {
        if (!painting) return
        strokeRow = -1
        songModel.endGesture()
    }

    // The rows scrolled under a held pointer (the cursor or the playhead
    // brought into view): the stroke goes on from the step now under it,
    // painting none of the steps that slid past.
    onScrollXChanged: if (painting) lastStep = stepAt(mouseX)

    onPressed: function(mouse) {
        // A second button pressed mid-stroke is not a new stroke.
        if (painting) return
        if (focusHome) focusHome.forceActiveFocus()
        const row = rowAt(mouse.y)
        if (row < 0 || count <= 0) return
        const step = stepAt(mouse.x)
        const left = mouse.button === Qt.LeftButton
        if (left && (mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier))) {
            modifiedPress(row, step, mouse.modifiers)
            return
        }
        lighting = left && !isLit(row, step)
        heard = false
        strokeRow = row
        strokeSection = songModel.currentSection
        lastStep = step
        songModel.beginGesture()
        paint(step)
    }
    onPositionChanged: function(mouse) {
        if (!painting) return
        if (songModel.currentSection !== strokeSection) {
            finish()
            return
        }
        const step = stepAt(mouse.x)
        if (step !== lastStep) paintTo(step)
    }
    onReleased: finish()
    onCanceled: finish()
}
