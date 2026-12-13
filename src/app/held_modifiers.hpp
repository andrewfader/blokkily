#pragma once

// Which of Shift, Ctrl and Alt the producer is holding down, for the hint
// line (features/hint_line.feature) to light the gestures a held key
// unlocks before the click. It watches every key event the application
// sees, so it knows whichever item has the keyboard, and lets every key go
// when the window loses the keyboard: a key released over another window
// never reaches this one, and must not come back up stuck.
//
// GUI thread only. It reads events and flips three flags; nothing here
// touches the song or the audio thread.

#include <QObject>

class QEvent;

class HeldModifiers : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool shift READ shift NOTIFY changed)
    Q_PROPERTY(bool ctrl READ ctrl NOTIFY changed)
    Q_PROPERTY(bool alt READ alt NOTIFY changed)

public:
    explicit HeldModifiers(QObject* parent = nullptr);

    [[nodiscard]] bool shift() const { return shift_; }
    [[nodiscard]] bool ctrl() const { return ctrl_; }
    [[nodiscard]] bool alt() const { return alt_; }

    // Install on the QGuiApplication; it never consumes an event.
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void changed();

private:
    void hold(int key, bool down);
    void letGoOfEverything();
    void takeHoldOfWhatIsDown();

    bool shift_ = false;
    bool ctrl_ = false;
    bool alt_ = false;
};
