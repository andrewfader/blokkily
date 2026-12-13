#include "held_modifiers.hpp"

#include <QEvent>
#include <QGuiApplication>
// QApplicationStateChangeEvent is declared beside QKeyEvent.
#include <QKeyEvent>
#include <QWindow>

HeldModifiers::HeldModifiers(QObject* parent) : QObject(parent) {}

bool HeldModifiers::eventFilter(QObject* watched, QEvent* event) {
    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
        hold(static_cast<QKeyEvent*>(event)->key(), event->type() == QEvent::KeyPress);
        break;
    case QEvent::ApplicationStateChange:
        if (static_cast<QApplicationStateChangeEvent*>(event)->applicationState() != Qt::ApplicationActive)
            letGoOfEverything();
        break;
    // Only the window's own loss of the keyboard: an item inside it losing
    // focus to another (a field let go) leaves the keys as they are.
    case QEvent::FocusOut:
        if (qobject_cast<QWindow*>(watched) != nullptr) letGoOfEverything();
        break;
    // A modifier pressed before the window had the keyboard never came as a
    // key press here; it is lit as the window takes the keyboard.
    case QEvent::FocusIn:
        if (qobject_cast<QWindow*>(watched) != nullptr) takeHoldOfWhatIsDown();
        break;
    default:
        break;
    }
    return false;
}

// The key itself says which modifier moved; its event's modifier flags do
// not agree across platforms on whether they include the key being pressed.
void HeldModifiers::hold(int key, bool down) {
    bool* flag = key == Qt::Key_Shift     ? &shift_
                 : key == Qt::Key_Control ? &ctrl_
                 : key == Qt::Key_Alt     ? &alt_
                                          : nullptr;
    if (flag == nullptr || *flag == down) return;
    *flag = down;
    emit changed();
}

// Only ever lights: what the keys' own events have lit stays lit, whatever
// the platform says is down.
void HeldModifiers::takeHoldOfWhatIsDown() {
    const auto down = QGuiApplication::queryKeyboardModifiers();
    if (down.testFlag(Qt::ShiftModifier)) hold(Qt::Key_Shift, true);
    if (down.testFlag(Qt::ControlModifier)) hold(Qt::Key_Control, true);
    if (down.testFlag(Qt::AltModifier)) hold(Qt::Key_Alt, true);
}

void HeldModifiers::letGoOfEverything() {
    if (!shift_ && !ctrl_ && !alt_) return;
    shift_ = ctrl_ = alt_ = false;
    emit changed();
}
