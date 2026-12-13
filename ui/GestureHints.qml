import QtQuick

// Tells the hint line what the item it sits in answers, while the pointer is
// over it: its name and its gestures (Hints.qml), or a sentence. A hover
// handler only watches; it takes no press, so the item's own mouse handling
// is untouched. Put it on an item that outlives the cells it covers (a lane,
// not a bar of it), so a song change that rebuilds the cells does not take it
// away from under the pointer.
HoverHandler {
    id: handler
    property string title: ""
    property var gestures: []
    property string sentence: ""

    // A hover handler can stay hovered over an item put away under a still
    // pointer (another view chosen from the keyboard), or switched off under
    // it (a light cleared by the click that was resting on it); a hidden or
    // switched-off item says nothing.
    readonly property bool speaking: enabled && hovered && target !== null && target.visible

    function report() {
        if (sentence !== "") Hints.say(handler, sentence)
        else Hints.show(handler, title, gestures)
    }
    onSpeakingChanged: speaking ? report() : Hints.clear(handler)
    // The editor's state moved on under the pointer (a clip chosen, a track
    // given the keys): the line follows it.
    onGesturesChanged: if (speaking) report()
    onTitleChanged: if (speaking) report()
    onSentenceChanged: if (speaking) report()
    Component.onDestruction: Hints.clear(handler)
}
