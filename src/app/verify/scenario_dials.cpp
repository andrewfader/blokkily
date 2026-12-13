// features/song_and_mixer.feature, the "one feel for every dial" scenarios,
// run by the bdd_dials gate (`--scenario dials`). The mixer's faders, a send
// and the click level are pressed, dragged, Shift-dragged and double-clicked
// as rendered, and the readouts typed into, with every change heard through
// the production render callback and counted in the history.

#include "verify/harness.hpp"

#include "blokkily/audio/mixer.hpp"
#include "blokkily/model/metronome.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <source_location>

namespace blokkily::verify {
namespace {

// The full span of a mixer fader, in dB, from its silent bottom to its top.
constexpr double kFaderSpanDb = 66.0;

void run_dials(VerifyContext& ctx) {
    auto* const window = ctx.window;
    auto& song = ctx.song;
    auto& pattern = ctx.pattern;
    auto& controller = ctx.controller;
    const auto check = [&ctx](bool ok, std::source_location at = std::source_location::current()) {
        if (!ok) std::cerr << "dials: check failed at line " << at.line() << '\n';
        ctx.check(ok);
    };
    // The mixer's rows follow the song a turn of the event loop later, and
    // the strip draws them on the next frame: both, before a handle is read.
    const auto lay_out = [window] {
        QCoreApplication::processEvents();
        (void)window->grabWindow();
        QCoreApplication::processEvents();
    };
    // Scrolls the mixer until the item is in its view, as a producer would.
    const auto reveal = [&](QQuickItem* item) {
        auto* scroll = ctx.named("mixerScroll");
        if (item == nullptr || scroll == nullptr) return;
        const double top = item->mapToItem(scroll, QPointF(0, 0)).y();
        const double contentY = scroll->property("contentY").toDouble();
        if (top < 0 || top + item->height() > scroll->height())
            scroll->setProperty("contentY", std::max(0.0, contentY + top - scroll->height() / 3.0));
        lay_out();
    };
    const auto gain = [&] { return song.song().tracks.at(0).mix.gain_db; };
    const auto pan = [&] { return song.song().tracks.at(0).mix.pan; };
    const auto near = [](double actual, double expected, double tolerance) {
        return std::abs(actual - expected) <= tolerance;
    };
    // The loudest sample of a key held on track 0's CLAP synth, which plays
    // a steady 0.25, through the production callback.
    const auto heard = [&]() -> float {
        song.selectTrack(0);
        (void)ctx.pump();
        if (!controller.auditionKey(60, true)) return -1.0F;
        (void)ctx.pump();
        const float peak = ctx.pump();
        controller.releaseAudition();
        (void)ctx.pump();
        (void)ctx.pump();
        return peak;
    };

    // The rendered fader of a dial, and where its handle is drawn.
    const auto slider_of = [&](const QString& name) {
        auto* slider = ctx.named(name);
        reveal(slider);
        return slider;
    };
    const auto handle_centre = [](QQuickItem* slider) {
        auto* handle = slider->property("handle").value<QQuickItem*>();
        if (handle == nullptr) return QPointF(slider->width() / 2, slider->height() / 2);
        return handle->mapToItem(slider, QPointF(handle->width() / 2, handle->height() / 2));
    };
    // How many pixels of drag cross the whole range: the handle's travel.
    const auto travel = [](QQuickItem* slider) { return slider->property("travel").toDouble(); };
    const auto press = [&](QQuickItem* item, QPointF at, Qt::KeyboardModifiers keys = Qt::NoModifier) {
        ctx.mouse_at(item, at, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton, keys);
    };
    const auto move = [&](QQuickItem* item, QPointF at, Qt::KeyboardModifiers keys = Qt::NoModifier) {
        ctx.mouse_at(item, at, QEvent::MouseMove, Qt::NoButton, Qt::LeftButton, keys);
        lay_out();
    };
    const auto release = [&](QQuickItem* item, QPointF at, Qt::KeyboardModifiers keys = Qt::NoModifier) {
        ctx.mouse_at(item, at, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton, keys);
        lay_out();
    };
    // A drag from the handle, dx pixels right in ten moves. The press lands
    // grip px right of the handle's centre, still on the handle.
    const auto drag_handle = [&](QQuickItem* slider, double dx, Qt::KeyboardModifiers keys,
                                 double grip = 0.0) {
        const QPointF from = handle_centre(slider) + QPointF(grip, 0);
        press(slider, from, keys);
        for (int step = 1; step <= 10; ++step) move(slider, from + QPointF(dx * step / 10.0, 0), keys);
        release(slider, from + QPointF(dx, 0), keys);
    };
    const auto double_click = [&](QQuickItem* item, QPointF at) {
        press(item, at);
        release(item, at);
        press(item, at);
        ctx.mouse_at(item, at, QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton);
        release(item, at);
    };
    const auto centre = [](QQuickItem* item) { return QPointF(item->width() / 2, item->height() / 2); };
    const auto type = [&](const QString& text) {
        for (const QChar glyph : text)
            ctx.type_key(static_cast<Qt::Key>(glyph.toUpper().unicode()), QString(glyph));
        lay_out();
    };
    const auto focused = [&] {
        auto* item = window->activeFocusItem();
        return item != nullptr ? item->objectName() : QString();
    };

    check(controller.verifyClap(ctx.parser.value("clap-fixture")));
    check(window->setProperty("view", "ALL"));
    song.selectTrack(0);
    song.setTrackGain(0, 0.0);
    lay_out();

    // ------------------------------------- grabbing the handle does not jump
    auto* fader = slider_of(QStringLiteral("gainDial0Slider"));
    check(VerifyContext::usable(fader, 100, 16));
    if (fader == nullptr) {
        ctx.finish("the mixer has no gain fader for track 0");
        return;
    }
    {
        controller.togglePlayback();
        for (int block = 0; block < 4; ++block) (void)ctx.pump();
        const auto* engine = controller.engine();
        const int rebuilds = controller.rebuildCount();
        // Pressed off its centre, as a hand grabs it: a slider that jumped to
        // the pointer would add those 5 px on top of the drag.
        drag_handle(fader, 10.0, Qt::NoModifier, 5.0);
        const double expected = 10.0 / travel(fader) * kFaderSpanDb;
        std::cerr << "dials: a 10 px drag from the handle moved the gain " << gain() << " dB, "
                  << expected << " expected\n";
        check(near(gain(), expected, 0.05));
        check(controller.engine() == engine && controller.rebuildCount() == rebuilds);
        // Grabbed again straight away, it carries on from there: the window
        // system calls the quick second press a double-click, but after a
        // drag it is a second grab, and does not reset.
        {
            const QPointF from = handle_centre(fader);
            press(fader, from);
            ctx.mouse_at(fader, from, QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton);
            for (int step = 1; step <= 10; ++step) move(fader, from + QPointF(-5.0 * step / 10.0, 0));
            release(fader, from + QPointF(-5.0, 0));
        }
        check(near(gain(), expected / 2, 0.05));
        check(song.undo() && near(gain(), expected, 0.05));
        check(ctx.transport.playing());
        controller.togglePlayback();
        song.undo();
        lay_out();
        check(gain() == 0.0);
    }
    ctx.reached("dials: grabbing a fader's handle does not jump it");

    // ------------------------------------------ Shift-drag moves it finely
    {
        song.setTrackGain(0, -30.0);
        lay_out();
        drag_handle(fader, 10.0, Qt::NoModifier);
        const double coarse = gain() - -30.0;
        song.undo();
        lay_out();
        check(gain() == -30.0);

        const float before = heard();
        drag_handle(fader, 100.0, Qt::ShiftModifier);
        const double fine = gain() - -30.0;
        std::cerr << "dials: 10 px plain moved " << coarse << " dB, 100 px with Shift " << fine
                  << " dB\n";
        check(coarse > 1.0 && near(fine, coarse, 0.05));
        const float after = heard();
        std::cerr << "dials: heard " << before << " before the fine drag, " << after << " after\n";
        check(before > 0.0F && near(after / before, db_to_linear(fine), 0.01));
        // One step of history: a single undo takes the whole drag back.
        check(song.undo() && gain() == -30.0);
        lay_out();

        // With Shift held, a press on the travel far from the handle takes
        // hold where the handle is rather than jumping there.
        const QPointF far = handle_centre(fader) + QPointF(60, 0);
        press(fader, far, Qt::ShiftModifier);
        release(fader, far, Qt::ShiftModifier);
        check(gain() == -30.0);

        // Shift pressed and let go mid-drag carries on from where it is.
        const QPointF from = handle_centre(fader);
        const double pixel_db = kFaderSpanDb / travel(fader);
        press(fader, from);
        move(fader, from + QPointF(20, 0));
        const double plain = gain();
        move(fader, from + QPointF(20, 0), Qt::ShiftModifier);
        check(gain() == plain);
        move(fader, from + QPointF(70, 0), Qt::ShiftModifier);
        const double shifted = gain();
        move(fader, from + QPointF(70, 0));
        check(gain() == shifted);
        release(fader, from + QPointF(70, 0));
        check(near(plain, -30.0 + 20 * pixel_db, 0.05) &&
              near(shifted, plain + 50 * pixel_db / 10, 0.05));
        check(song.undo() && gain() == -30.0);
        song.setTrackGain(0, 0.0);
        lay_out();
    }
    ctx.reached("dials: Shift-drag moves a fader finely");

    // ------------------- a double-click on the travel resets in one step
    {
        song.setTrackGain(0, -20.0);
        lay_out();
        // Away from the handle: the first click jumps the fader there, and
        // the reset takes the jump with it, so one undo is back at -20 dB.
        const QPointF away = handle_centre(fader) - QPointF(40, 0);
        const auto steps = song.history().size();
        double_click(fader, away);
        check(gain() == 0.0 && song.history().size() == steps + 1);
        check(song.undo() && gain() == -20.0);
        // A fader already at its default is left alone: no step is made.
        song.setTrackGain(0, 0.0);
        lay_out();
        const auto at_default = song.history().size();
        double_click(fader, handle_centre(fader));
        check(gain() == 0.0 && song.history().size() == at_default);
    }
    ctx.reached("dials: a double-click on the travel resets in one step");

    // -------------------------------------------- a send resets on double-click
    {
        check(song.addReturn() == 0);
        // Twice: the strip grows for its send row, then the row lays itself out.
        lay_out();
        lay_out();
        const float dry = heard();
        song.setSendLevel(0, 0, -12.0);
        lay_out();
        const float sent = heard();
        auto* send = slider_of(QStringLiteral("send0_0"));
        check(VerifyContext::usable(send, 100, 16));
        if (send != nullptr) double_click(send, handle_centre(send));
        const auto& sends = song.song().tracks.at(0).sends;
        const double level = sends.empty() ? 0.0 : sends[0].level_db;
        const float reset = heard();
        std::cerr << "dials: dry " << dry << ", sent at -12 dB " << sent << ", after a double-click "
                  << reset << " with the send at " << level << " dB\n";
        check(level <= -90.0);
        // Reset to the bottom, it reads off, as a send never turned up does.
        lay_out();
        auto* send_readout = ctx.named(QStringLiteral("sendReadout0_0"));
        check(send_readout != nullptr && send_readout->property("text").toString() == "off");
        check(dry > 0.0F && near(sent / dry, 1.0 + db_to_linear(-12.0), 0.01) &&
              near(reset, dry, 0.01 * dry));
        // The reset is one step of history.
        check(song.undo());
        const auto& undone = song.song().tracks.at(0).sends;
        check(!undone.empty() && undone[0].level_db == -12.0);
        song.setSendLevel(0, 0, -96.0);
        lay_out();
    }
    ctx.reached("dials: a send resets on double-click");

    // ------------------------------------------- the click level resets too
    {
        song.setMetronomeLevelDb(3.0);
        lay_out();
        auto* click_level = ctx.named(QStringLiteral("clickLevel"));
        check(VerifyContext::usable(click_level, 60, 12));
        if (click_level != nullptr) double_click(click_level, handle_centre(click_level));
        check(song.metronomeLevelDb() == blokkily::MetronomeSettings{}.level_db);
    }
    ctx.reached("dials: the click level resets on double-click");

    // ------------------------------------------- the readout takes a typed value
    auto* readout = ctx.named(QStringLiteral("gainDial0Readout"));
    auto* entry = ctx.named(QStringLiteral("gainDial0Entry"));
    check(VerifyContext::usable(readout, 20, 8) && entry != nullptr && !entry->isVisible());
    if (readout != nullptr && entry != nullptr) {
        double_click(readout, centre(readout));
        check(entry->isVisible() && entry->hasActiveFocus());
        type(QStringLiteral("-6"));
        check(gain() == 0.0);
        ctx.type_key(Qt::Key_Return, QStringLiteral("\r"));
        lay_out();
        check(gain() == -6.0 && !entry->isVisible() && focused() == "noteEntry");
        check(song.undo() && gain() == 0.0);
        check(song.redo() && gain() == -6.0);
        // The keys are the editors' again: Z writes a note and steps on.
        const int step = pattern.selectedStep();
        type(QStringLiteral("z"));
        check(pattern.hasStep(step) && pattern.selectedStep() == step + 1 && gain() == -6.0);

        // Escape lets the typed text go.
        double_click(readout, centre(readout));
        check(entry->isVisible() && entry->hasActiveFocus());
        type(QStringLiteral("12"));
        ctx.type_key(Qt::Key_Escape, QString());
        lay_out();
        check(gain() == -6.0 && !entry->isVisible() && focused() == "noteEntry");

        // A decimal comma is a decimal point: a German number pad types one.
        double_click(readout, centre(readout));
        type(QStringLiteral("-6,5"));
        ctx.type_key(Qt::Key_Return, QStringLiteral("\r"));
        lay_out();
        check(near(gain(), -6.5, 1e-9));
        // Return on the readout as it stands is no edit and no step.
        const auto steps = song.history().size();
        double_click(readout, centre(readout));
        ctx.type_key(Qt::Key_Return, QStringLiteral("\r"));
        lay_out();
        check(near(gain(), -6.5, 1e-9) && song.history().size() == steps && !entry->isVisible());
        // "-inf" is the bottom of the fader, as a silent one reads.
        double_click(readout, centre(readout));
        type(QStringLiteral("-inf"));
        ctx.type_key(Qt::Key_Return, QStringLiteral("\r"));
        lay_out();
        check(gain() <= -90.0 && readout->property("text").toString().startsWith("-inf"));
        check(song.undo() && near(gain(), -6.5, 1e-9));
        song.setTrackGain(0, -6.0);
        lay_out();

        // A click into another text field lets the typed text go, and that
        // field keeps the keys rather than losing them to the editors.
        auto* prompt = ctx.named(QStringLiteral("promptField"));
        double_click(readout, centre(readout));
        check(entry->isVisible() && prompt != nullptr);
        if (prompt != nullptr) prompt->forceActiveFocus(Qt::MouseFocusReason);
        lay_out();
        check(gain() == -6.0 && !entry->isVisible() && focused() == "promptField");
        if (auto* home = ctx.named(QStringLiteral("noteEntry"))) home->forceActiveFocus();
        song.setTrackGain(0, 0.0);
        lay_out();
    }
    ctx.reached("dials: the readout takes a typed value");

    // --------------------------------------------- a pan typed as L20 lands left
    auto* pan_readout = ctx.named(QStringLiteral("panDial0Readout"));
    auto* pan_entry = ctx.named(QStringLiteral("panDial0Entry"));
    check(VerifyContext::usable(pan_readout, 10, 8) && pan_entry != nullptr);
    if (pan_readout != nullptr && pan_entry != nullptr) {
        double_click(pan_readout, centre(pan_readout));
        type(QStringLiteral("L20"));
        check(pan_entry->property("text").toString() == "L20");
        // The evidence: the inline field over the pan readout, L20 typed.
        check(ctx.save_screenshot());
        ctx.type_key(Qt::Key_Return, QStringLiteral("\r"));
        lay_out();
        std::cerr << "dials: L20 typed into the pan readout set the pan to " << pan() << '\n';
        check(near(pan(), -0.2, 1e-9) && !pan_entry->isVisible());
        check(ctx.named(QStringLiteral("panDial0Readout"))->property("text").toString() == "L20");
        // A plain number is percent too, as the readout counts: -35 is L35.
        double_click(pan_readout, centre(pan_readout));
        type(QStringLiteral("-35"));
        ctx.type_key(Qt::Key_Return, QStringLiteral("\r"));
        lay_out();
        check(near(pan(), -0.35, 1e-9));
    }
    ctx.reached("dials: a pan typed as L20 lands left");

    // ------------------------ a velocity is typed in the units it reads in
    auto* velocity_readout = ctx.named(QStringLiteral("velocityDialReadout"));
    auto* velocity_entry = ctx.named(QStringLiteral("velocityDialEntry"));
    check(velocity_readout != nullptr && velocity_entry != nullptr);
    if (velocity_readout != nullptr && velocity_entry != nullptr) {
        // The note Z wrote above, chosen for the inspector, which is
        // scrolled into view below the editors as a producer would.
        const int step = pattern.selectedStep() - 1;
        pattern.selectStep(step);
        lay_out();
        if (auto* scroll = ctx.named(QStringLiteral("editorScroll"))) {
            const double top = velocity_readout->mapToItem(scroll, QPointF(0, 0)).y();
            scroll->setProperty("contentY", std::max(0.0, scroll->property("contentY").toDouble()
                                                              + top - scroll->height() / 2.0));
            lay_out();
        }
        check(pattern.hasStep(step));
        const auto units = [&] { return pattern.selected().value("velocityUnits").toInt(); };
        const int before = units();
        check(VerifyContext::usable(velocity_readout, 8, 8));
        double_click(velocity_readout, centre(velocity_readout));
        type(QStringLiteral("64"));
        ctx.type_key(Qt::Key_Return, QStringLiteral("\r"));
        lay_out();
        std::cerr << "dials: 64 typed into the velocity readout gave velocity " << units() << '\n';
        check(units() == 64 && velocity_readout->property("text").toString() == "64");
        check(song.undo() && units() == before);
    }
    ctx.reached("dials: a velocity is typed in the units it reads in");

    ctx.finish("every dial grabs without a jump, fines with Shift, resets on a double-click and takes typed values");
}

[[maybe_unused]] const bool registered = register_scenario("dials", run_dials);

} // namespace
} // namespace blokkily::verify
