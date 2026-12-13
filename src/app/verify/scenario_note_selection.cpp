// features/note_selection.feature, run by bdd_note_selection: several notes
// are chosen in the rendered piano roll with Shift - a click each, a band
// dragged across them, or a key of the roll's keyboard for every note of its
// pitch - and moved by dragging one of them, deleted, copied and pasted,
// transposed, nudged, lengthened and repeated after themselves, each as one
// step of history. Ctrl+Shift+A chooses the rest and Escape lets them go.
// Everything is driven through pointer and key events at the real window.
#include "verify/harness.hpp"

#include "pattern_model.hpp"
#include "song_model.hpp"

#include <QColor>
#include <QCoreApplication>

#include <iostream>
#include <set>
#include <source_location>

namespace blokkily::verify {
namespace {

void run_note_selection(VerifyContext& ctx) {
    auto& c = ctx.controller;
    auto& song = ctx.song;
    auto& pattern = ctx.pattern;
    auto* const window = ctx.window;
    const auto check = [&](bool ok, std::source_location loc = std::source_location::current()) {
        if (!ok) std::cerr << "note selection failed at " << loc.line() << '\n';
        ctx.check(ok);
    };
    const auto layout = [&] { QCoreApplication::processEvents(); (void)window->grabWindow(); };
    // The notes of the open part, as (step, key).
    const auto notes = [&] {
        std::set<std::pair<int, int>> found;
        for (int step = 0; step < pattern.stepCount(); ++step)
            for (int key = 0; key < 128; ++key)
                if (pattern.rollNoteDuration(step, key) > 0) found.insert({step, key});
        return found;
    };

    check(c.verifyClap(ctx.parser.value("clap-fixture")));
    check(window->setProperty("view", "PIANO"));
    song.selectTrack(0);
    for (int step = 0; step < pattern.stepCount(); ++step) pattern.clearStep(step);
    for (const auto& [step, key] : {std::pair{0, 60}, {4, 64}, {8, 67}, {12, 72}})
        pattern.setStepKey(step, key);
    pattern.clearNoteSelection();
    layout();
    const auto written = notes();
    check(written.size() == 4);

    auto* input = ctx.named("rollInput");
    auto* area = input != nullptr ? input->parentItem() : nullptr;    check(input != nullptr && area != nullptr && VerifyContext::usable(input, 300, 150));
    if (input == nullptr || area == nullptr) {
        ctx.finish("the piano roll was not found");
        return;
    }
    // The middle of a note's lane, a little into its step, in the roll's input.
    const auto at = [&](double step, int key) {
        const double lane_width = area->property("laneWidth").toDouble();
        const double lane_height = area->property("laneHeight").toDouble();
        const double scroll = area->property("scrollX").toDouble();
        const int high = pattern.property("highKey").toInt();
        return QPointF(step * lane_width - scroll + lane_width * 0.3, (high - key + 0.5) * lane_height);
    };
    const auto press = [&](QPointF point, Qt::KeyboardModifiers held) {
        ctx.mouse_at(input, point, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton, held);
    };
    const auto move = [&](QPointF point, Qt::KeyboardModifiers held) {
        ctx.mouse_at(input, point, QEvent::MouseMove, Qt::NoButton, Qt::LeftButton, held);
    };
    const auto release = [&](QPointF point, Qt::KeyboardModifiers held) {
        ctx.mouse_at(input, point, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton, held);
        layout();
    };

    // ----------------------------------------------- Shift-click chooses
    for (const auto& [step, key] : {std::pair{4, 64}, {8, 67}}) {
        press(at(step, key), Qt::ShiftModifier);
        release(at(step, key), Qt::ShiftModifier);
    }
    check(pattern.noteSelectionCount() == 2 && pattern.isNoteSelected(4, 64) && pattern.isNoteSelected(8, 67));
    check(notes() == written);
    ctx.reached("note selection: Shift-clicks choose two notes and change none");

    // ------------------------------------ dragging one moves them both
    {
        const QPointF from = at(4, 64);
        const QPointF to = at(5, 66);
        press(from, Qt::NoModifier);
        for (int step = 1; step <= 6; ++step) move(from + (to - from) * (step / 6.0), Qt::NoModifier);
        release(to, Qt::NoModifier);
        const std::set<std::pair<int, int>> moved{{0, 60}, {5, 66}, {9, 69}, {12, 72}};
        std::cerr << "after the drag:";
        for (const auto& [step, key] : notes()) std::cerr << ' ' << step << ':' << key;
        std::cerr << '\n';
        check(notes() == moved && pattern.isNoteSelected(5, 66) && pattern.isNoteSelected(9, 69));
        if (ctx.parser.isSet("screenshot")) {
            QString path = ctx.parser.value("screenshot");
            check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-chosen.png")));
        }
        check(song.undo());
        layout();
        check(notes() == written);
    }
    ctx.reached("note selection: a chosen note dragged moves every chosen note, one undo puts them back");

    // ---------------------------------------- a band chooses, Delete removes
    {
        const QPointF from = at(-0.2 + 0.0, 70) + QPointF(0, 0);
        const QPointF to = at(8.6, 59);
        press(QPointF(std::max(1.0, from.x()), from.y()), Qt::ShiftModifier);
        for (int step = 1; step <= 6; ++step)
            move(QPointF(std::max(1.0, from.x()), from.y()) + (to - QPointF(std::max(1.0, from.x()), from.y())) * (step / 6.0),
                 Qt::ShiftModifier);
        auto* band = ctx.named("rollBand");
        check(band != nullptr && band->isVisible() && band->width() > 20 && band->height() > 20);
        release(to, Qt::ShiftModifier);
        std::cerr << "the band chose " << pattern.noteSelectionCount() << '\n';
        check(pattern.noteSelectionCount() == 3 && pattern.isNoteSelected(0, 60) &&
              pattern.isNoteSelected(4, 64) && pattern.isNoteSelected(8, 67) && !pattern.isNoteSelected(12, 72));
        ctx.type_key(Qt::Key_Delete, QString());
        layout();
        check(notes() == std::set<std::pair<int, int>>{{12, 72}});
        check(song.undo());
        layout();
        check(notes() == written);
    }
    ctx.reached("note selection: a Shift band chooses the notes it covers, Delete removes just those");

    // ----------------------------------- every note, copied and pasted
    {
        ctx.chord_key(Qt::Key_A, Qt::ControlModifier);
        layout();
        check(pattern.noteSelectionCount() == 4);
        ctx.chord_key(Qt::Key_C, Qt::ControlModifier);
        check(pattern.notesCopied());
        pattern.selectStep(2);
        ctx.chord_key(Qt::Key_V, Qt::ControlModifier);
        layout();
        auto pasted = written;
        for (const auto& note : std::set<std::pair<int, int>>{{2, 60}, {6, 64}, {10, 67}, {14, 72}}) pasted.insert(note);
        check(notes() == pasted && pattern.noteSelectionCount() == 4 && pattern.isNoteSelected(14, 72));
        // The pasted notes are chosen: Shift+Up takes them up together.
        ctx.chord_key(Qt::Key_Up, Qt::ShiftModifier);
        layout();
        check(pattern.rollNoteDuration(2, 61) > 0 && pattern.rollNoteDuration(14, 73) > 0 &&
              pattern.rollNoteDuration(0, 60) > 0);
        check(song.undo() && song.undo());
        layout();
        check(notes() == written);
    }
    ctx.reached("note selection: Ctrl+A, Ctrl+C and Ctrl+V copy every note, Shift+Up transposes those chosen");

    // A step chosen elsewhere lets the notes go, so Delete clears just that step.
    pattern.selectAllNotes();
    pattern.selectStep(3);
    check(pattern.noteSelectionCount() == 0);
    ctx.reached("note selection: moving the cursor elsewhere lets the chosen notes go");

    // What the tracker's row for `step` shows, read off the rendered row. The
    // tracker shares the window with the roll only in the ALL view.
    const auto tracker_row = [&](int step) {
        check(window->setProperty("view", "ALL"));
        layout();
        auto* row = ctx.named(QStringLiteral("trackerRow%1").arg(step));
        const auto shown = row != nullptr ? row->property("row").toMap() : QVariantMap{};
        check(window->setProperty("view", "PIANO"));
        layout();
        return shown;
    };
    const auto history_steps = [&] { return song.property("history").toList().size(); };
    const auto shift_click = [&](int step, int key) {
        press(at(step, key), Qt::ShiftModifier);
        release(at(step, key), Qt::ShiftModifier);
    };

    // ---------------------------------------- Alt+Up lengthens those chosen
    {
        pattern.clearNoteSelection();
        shift_click(4, 64);
        shift_click(8, 67);
        check(pattern.noteSelectionCount() == 2);
        const int before = pattern.rollNoteDuration(4, 64);
        const int untouched = pattern.rollNoteDuration(0, 60);
        ctx.chord_key(Qt::Key_Up, Qt::AltModifier);
        layout();
        check(pattern.rollNoteDuration(4, 64) == before + 120 && pattern.rollNoteDuration(8, 67) == before + 120);
        check(pattern.rollNoteDuration(0, 60) == untouched && pattern.rollNoteDuration(12, 72) == untouched);
        check(tracker_row(4).value("duration").toInt() == before + 120 &&
              tracker_row(8).value("duration").toInt() == before + 120 &&
              tracker_row(12).value("duration").toInt() == untouched);
        check(pattern.noteSelectionCount() == 2);
        check(song.undo());
        layout();
        check(pattern.rollNoteDuration(4, 64) == before && pattern.rollNoteDuration(8, 67) == before);
        // Alt+Down shortens them a step, no shorter than 30 ticks; these
        // quarter-step notes stop there.
        const int shortened = 30;
        ctx.chord_key(Qt::Key_Down, Qt::AltModifier);
        layout();
        check(pattern.rollNoteDuration(4, 64) == shortened && pattern.rollNoteDuration(8, 67) == shortened);
        check(pattern.rollNoteDuration(0, 60) == untouched);
        check(song.undo());
        layout();
    }
    ctx.reached("note selection: Alt+Up and Alt+Down resize every chosen note and no other, one undo each");

    // ------------------------------------- Alt+Right nudges them together
    {
        ctx.chord_key(Qt::Key_A, Qt::ControlModifier);
        layout();
        check(pattern.noteSelectionCount() == 4);
        for (int press_count = 0; press_count < 3; ++press_count) ctx.chord_key(Qt::Key_Right, Qt::AltModifier);
        layout();
        for (const auto& [step, key] : written) {
            pattern.selectStep(step);
            check(pattern.selected().value("micro").toInt() == 3);
        }
        ctx.chord_key(Qt::Key_Left, Qt::AltModifier);
        layout();
        for (const auto& [step, key] : written) {
            pattern.selectStep(step);
            check(pattern.selected().value("micro").toInt() == 2);
        }
        // Moving the cursor across the chosen notes kept them chosen.
        check(pattern.noteSelectionCount() == 4);
        check(notes() == written);
        for (int undo = 0; undo < 4; ++undo) check(song.undo());
        layout();
        pattern.selectStep(4);
        check(pattern.selected().value("micro").toInt() == 0);
    }
    ctx.reached("note selection: Alt+Right three times plays every chosen note 3 ticks late");

    // ----------------------------- Ctrl+D repeats a phrase after itself
    {
        check(song.setPatternSteps(32));
        for (int step = 0; step < pattern.stepCount(); ++step) pattern.clearStep(step);
        for (const auto& [step, key] : {std::pair{0, 60}, {2, 64}, {20, 72}}) {
            pattern.setStepKey(step, key);
            pattern.setStepDuration(step, 120);
        }
        layout();
        const auto phrase = notes();
        // What was last copied: all three notes.
        pattern.selectAllNotes();
        ctx.chord_key(Qt::Key_C, Qt::ControlModifier);
        pattern.clearNoteSelection();
        shift_click(0, 60);
        shift_click(2, 64);
        check(pattern.noteSelectionCount() == 2);
        ctx.chord_key(Qt::Key_D, Qt::ControlModifier);
        layout();
        auto repeated = phrase;
        repeated.insert({{4, 60}, {6, 64}});
        check(notes() == repeated);
        check(pattern.noteSelectionCount() == 2 && pattern.isNoteSelected(4, 60) && pattern.isNoteSelected(6, 64));
        // Ctrl+V still pastes the three notes copied before the repeat.
        pattern.selectStep(8);
        ctx.chord_key(Qt::Key_V, Qt::ControlModifier);
        layout();
        auto pasted = repeated;
        pasted.insert({{8, 60}, {10, 64}, {28, 72}});
        check(notes() == pasted);
        check(song.undo());
        layout();
        check(notes() == repeated);
        check(song.undo());
        layout();
        check(notes() == phrase);
    }
    ctx.reached("note selection: Ctrl+D repeats the chosen notes on the next beat, leaving the clipboard alone");

    // ------------------------ a repeat past the end of the part is left out
    {
        pattern.setStepKey(30, 60);
        pattern.setStepKey(31, 64);
        layout();
        const auto before = notes();
        pattern.selectNote(30, 60, false);
        pattern.selectNote(31, 64, true);
        const auto steps = history_steps();
        ctx.chord_key(Qt::Key_D, Qt::ControlModifier);
        layout();
        check(notes() == before && history_steps() == steps);
        check(pattern.noteSelectionCount() == 2 && pattern.isNoteSelected(30, 60));
        // It says why, rather than doing nothing.
        const auto notices = c.notices();
        const auto last = notices.isEmpty() ? QVariantMap{} : notices.back().toMap();
        check(last.value("level").toString() == "warning" && last.value("text").toString().contains("No room"));
        check(song.setPatternSteps(16));
    }
    ctx.reached("note selection: Ctrl+D adds nothing, and no history, when the copy would leave the part");

    // ------------------------- Shift on a key chooses every note of its pitch
    for (int step = 0; step < pattern.stepCount(); ++step) pattern.clearStep(step);
    for (const auto& [step, key] : {std::pair{0, 60}, {4, 60}, {8, 60}, {2, 64}, {6, 64}}) pattern.setStepKey(step, key);
    pattern.clearNoteSelection();
    layout();
    // The cursor rests on an E4 that is not chosen.
    pattern.selectStep(6);
    layout();
    const auto pitches = notes();
    const std::set<std::pair<int, int>> c4s{{0, 60}, {4, 60}, {8, 60}};
    const std::set<std::pair<int, int>> e4s{{2, 64}, {6, 64}};
    const auto chosen = [&] {
        std::set<std::pair<int, int>> found;
        for (const auto& note : notes())
            if (pattern.isNoteSelected(note.first, note.second)) found.insert(note);
        return found;
    };
    auto* c4_key = ctx.named("rollKey60");
    check(VerifyContext::usable(c4_key, 10, 3));
    const QPointF key_middle = c4_key != nullptr ? QPointF(c4_key->width() / 2, c4_key->height() / 2) : QPointF();
    const auto click_key = [&](Qt::KeyboardModifiers held) {
        ctx.mouse_at(c4_key, key_middle, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton, held);
        const bool sounded = c.auditioning();
        ctx.mouse_at(c4_key, key_middle, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton, held);
        layout();
        return sounded;
    };
    {
        // A plain press is still a key to hear the pitch on.
        check(click_key(Qt::NoModifier));
        check(pattern.noteSelectionCount() == 0);
        const auto steps = history_steps();
        check(!click_key(Qt::ShiftModifier));
        check(chosen() == c4s && notes() == pitches && history_steps() == steps);
        auto* mark = ctx.named("rollKeyChosen60");
        auto* unmarked = ctx.named("rollKeyChosen64");
        check(mark != nullptr && mark->isVisible() && mark->width() >= 3);
        check(unmarked != nullptr && !unmarked->isVisible());
        // Amber is what the keys will change: the chosen notes, not the
        // cursor's E4, which is drawn like every other note left alone.
        const auto fill = [&](int step, int key) {
            auto* voice = ctx.named(QStringLiteral("rollVoice%1_%2").arg(step).arg(key));
            return voice != nullptr ? voice->property("color").value<QColor>() : QColor();
        };
        check(pattern.selectedStep() == 6 && fill(0, 60).isValid() && fill(6, 64).isValid());
        check(fill(6, 64) != fill(0, 60) && fill(6, 64) == fill(2, 64));
        check(ctx.save_screenshot());
        check(!click_key(Qt::ShiftModifier));
        check(pattern.noteSelectionCount() == 0 && !mark->isVisible());
    }
    ctx.reached("note selection: Shift on a key of the roll chooses every note of that pitch, silently; again lets them go");

    // ------------------------- Ctrl+Shift+A chooses the rest, Escape lets go
    {
        check(!click_key(Qt::ShiftModifier));
        check(chosen() == c4s);
        ctx.chord_key(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
        layout();
        check(chosen() == e4s);
        // A sheet open over the window takes the first Escape for itself.
        auto* keys_sheet = window->findChild<QObject*>("keysSheet");
        ctx.chord_key(Qt::Key_Slash, Qt::ControlModifier);
        check(keys_sheet != nullptr && keys_sheet->property("opened").toBool());
        ctx.type_key(Qt::Key_Escape, QString());
        check(keys_sheet != nullptr && !keys_sheet->property("opened").toBool());
        check(chosen() == e4s);
        // So does the tour, even when a click has taken the keyboard from it.
        auto* tour = ctx.named("tutorial");
        check(tour != nullptr && QMetaObject::invokeMethod(tour, "start"));
        layout();
        if (auto* editors = ctx.named("noteEntry")) editors->forceActiveFocus();
        check(tour != nullptr && tour->property("running").toBool() && !tour->hasActiveFocus());
        ctx.type_key(Qt::Key_Escape, QString());
        layout();
        check(tour != nullptr && !tour->property("running").toBool());
        check(chosen() == e4s);
        ctx.type_key(Qt::Key_Escape, QString());
        layout();
        check(pattern.noteSelectionCount() == 0 && notes() == pitches);
    }
    ctx.reached("note selection: Ctrl+Shift+A chooses the notes not chosen, Escape lets every note go");

    // ------------------------- without notes chosen the keys edit the step
    {
        pattern.selectStep(4);
        const int before = pattern.stepDuration(4);
        ctx.chord_key(Qt::Key_Up, Qt::AltModifier);
        ctx.chord_key(Qt::Key_D, Qt::ControlModifier);
        layout();
        check(pattern.stepDuration(4) == before + 120);
        check(pattern.selectedStep() == 5 && pattern.stepKey(5) == 60 && pattern.stepDuration(5) == before + 120);
        check(tracker_row(5).value("active").toBool());
    }
    ctx.reached("note selection: with nothing chosen Alt+Up and Ctrl+D still edit the step under the cursor");

    ctx.finish("several notes chosen in the piano roll, moved, deleted, copied, transposed, nudged, lengthened "
               "and repeated together");
}

[[maybe_unused]] const bool registered = register_scenario("note_selection", run_note_selection);

} // namespace
} // namespace blokkily::verify
