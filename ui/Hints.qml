pragma Singleton
import QtQuick

// What the hint line at the foot of the window says (HintLine.qml): the name
// of what the pointer rests on, the gestures it answers, and a held dial's
// value. Whatever the pointer is over writes here, through show() for an
// editor's gestures or say() for a button's sentence, and takes it back with
// clear() when the pointer leaves.
//
// Hovers nest (a track header inside the arrangement, the ruler over its
// lanes), so every writer still under the pointer is remembered, the
// innermost last: it is the one shown, and when it clears, the one around
// it speaks again. A writer can only take back its own words, so a hover
// never blanks what another said after it.
//
// The pointer's whereabouts belong to the window. Nothing here reaches the
// song or any model.
QtObject {
    id: hints

    // SETTINGS · WINDOW · HINT LINE; the window sets it. Off, buttons go
    // back to their tooltips.
    property bool lineShown: true

    // Each writer still under the pointer, innermost last:
    // { owner, title, gestures, text, value }.
    property var speakers: []
    readonly property var current: speakers.length > 0 ? speakers[speakers.length - 1] : null

    // Who is speaking, what it is called, and the gestures it answers, each
    // { mods: "" | "Shift" | "Ctrl" | "Alt", act: a pointer action or a key,
    //   says: two or three words }.
    readonly property var owner: current ? current.owner : null
    readonly property string title: current ? current.title : ""
    readonly property var gestures: current ? current.gestures : []
    // A plain sentence instead of gestures: what a button does, and its key.
    readonly property string text: current ? current.text : ""
    // A held dial's value, in the words its strip shows.
    readonly property string value: current ? current.value : ""

    // The pointer actions, worded once so every editor says them alike.
    readonly property string click: qsTr("click")
    readonly property string drag: qsTr("drag")
    readonly property string rightClick: qsTr("right-click")
    readonly property string doubleClick: qsTr("double-click")
    readonly property string wheel: qsTr("wheel")

    function show(who, title, gestures) {
        speak(who, { title: title, gestures: gestures, text: "" })
    }
    function say(who, sentence) {
        speak(who, { title: "", gestures: [], text: sentence })
    }
    // The value rides along with whatever its owner last said.
    function showValue(who, value) {
        const index = indexOf(who)
        if (index < 0) speak(who, { title: "", gestures: [], text: "", value: value })
        else replace(index, Object.assign({}, speakers[index], { value: value }))
    }
    function clear(who) {
        const index = indexOf(who)
        if (index < 0) return
        const remaining = speakers.slice()
        remaining.splice(index, 1)
        speakers = remaining
    }

    // A writer already speaking keeps its place among the nested hovers and
    // only changes its words (an editor whose state moved on under the
    // pointer). A new one goes under any writer that lies inside it: the
    // pointer entering a ruler and the arrangement around it at once is
    // told about the ruler, whichever of the two reports first.
    function speak(who, words) {
        const index = indexOf(who)
        const value = index >= 0 ? speakers[index].value : ""
        const entry = Object.assign({ owner: who, value: value }, words)
        if (index >= 0) {
            replace(index, entry)
            return
        }
        let at = speakers.length
        while (at > 0 && encloses(who, speakers[at - 1].owner)) --at
        const updated = speakers.slice()
        updated.splice(at, 0, entry)
        speakers = updated
    }
    // Whether inner's item lies inside outer's. A hover handler speaks for
    // the item it sits in.
    function encloses(outer, inner) {
        const outerItem = itemOf(outer)
        for (let item = itemOf(inner); item; item = item.parent)
            if (item === outerItem) return true
        return false
    }
    function itemOf(who) { return who && who.target !== undefined ? who.target : who }
    function replace(index, entry) {
        const updated = speakers.slice()
        updated[index] = entry
        speakers = updated
    }
    function indexOf(who) {
        for (let index = 0; index < speakers.length; ++index)
            if (speakers[index].owner === who) return index
        return -1
    }
}
