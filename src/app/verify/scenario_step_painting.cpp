// features/step_painting.feature, the scenarios run by bdd_step_painting
// (`--scenario step_painting`): steps are painted by pressing and dragging
// along the rendered step grid and the rendered track list, and erased with
// the right button. Each stroke goes through the real row-wide mouse area,
// press, moves and release, and is read back from the rendered editors, the
// canonical song and the production render callback, where the CLAP fixture
// holds 0.25 DC while a note sounds.
#include "verify/harness.hpp"

#include <QCoreApplication>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <set>
#include <source_location>
#include <string>
#include <vector>

namespace blokkily::verify {
namespace {

constexpr int drums = 0;
constexpr int hats = 1;
// The key a fresh step is written at: the tracker's entry octave, 3.
constexpr int entry_key = 48;
// At 60 BPM a sixteenth lasts 12000 samples at 48 kHz; the pump renders
// blocks of 512 frames.
constexpr int samples_per_step = 12000;
constexpr int frames_per_block = 512;

// The steps (sixteenths) a part holds notes on.
std::set<int> steps_of(const blokkily::Pattern& part) {
    std::set<int> steps;
    for (const auto& trigger : part.events())
        steps.insert(static_cast<int>(trigger.start / PatternModel::ticks_per_step));
    return steps;
}

std::set<int> span(int first, int last) {
    std::set<int> steps;
    for (int step = first; step <= last; ++step) steps.insert(step);
    return steps;
}

// Two tracks, each the CLAP fixture, and two empty patterns: BEAT, one bar
// placed at bar 1 so both tracks play their parts of it there, and LONG,
// eight bars after it, too long for the step grid to show at once.
blokkily::Song painting_song(const blokkily::InstrumentSlot& synth) {
    blokkily::Song song;
    song.patterns.clear();
    song.sections.clear();
    song.clips.clear();
    song.tracks.assign(2, blokkily::Track{});
    song.tracks[drums].name = "DRUMS";
    song.tracks[hats].name = "HATS";
    for (auto& track : song.tracks) track.instrument = synth;
    const auto beat = song.add_section("BEAT", 1920, 480);
    (void)song.place_section(beat, 0);
    const auto long_pattern = song.add_section("LONG", 8 * 1920, 480);
    (void)song.place_section(long_pattern, 1920);
    return song;
}

void run_step_painting(VerifyContext& ctx) {
    auto& c = ctx.controller;
    auto& song = ctx.song;
    auto& pattern = ctx.pattern;
    auto* const window = ctx.window;
    const auto check = [&](bool ok, std::source_location loc = std::source_location::current()) {
        if (!ok) std::cerr << "step painting failed at line " << loc.line() << '\n';
        ctx.check(ok);
    };
    const auto layout = [&] {
        QCoreApplication::processEvents();
        (void)window->grabWindow();
        VerifyContext::settle(20);
    };
    const auto part_of = [&](int track) -> const blokkily::Pattern& {
        return song.song().patterns.at(static_cast<std::size_t>(song.partOf(song.currentSection(), track))).pattern;
    };
    // What the rendered grid shows lit, step by step.
    const auto lit_in_grid = [&] {
        std::set<int> lit;
        for (int step = 0; step < pattern.stepCount(); ++step)
            if (ctx.rendered_step(step)) lit.insert(step);
        return lit;
    };

    // A stroke along a row of rendered cells: a press on the first, a move to
    // each cell named in `path`, and a release on the last, as a hand drags.
    const auto stroke = [&](const std::vector<QQuickItem*>& path, Qt::MouseButton button,
                            Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        // Where each cell is, read before the press: a stroke on the track
        // list selects its track, which builds the rows, and their cells,
        // again.
        std::vector<QPointF> points;
        for (auto* cell : path) {
            check(VerifyContext::usable(cell, 8, 8));
            if (cell == nullptr) return;
            points.push_back(cell->mapToScene(QPointF(cell->width() / 2, cell->height() / 2)));
        }
        if (points.empty()) return;
        auto* const scene = window->contentItem();
        ctx.mouse_at(scene, points.front(), QEvent::MouseButtonPress, button, button, modifiers);
        for (std::size_t at = 1; at < points.size(); ++at)
            ctx.mouse_at(scene, points[at], QEvent::MouseMove, Qt::NoButton, button, modifiers);
        ctx.mouse_at(scene, points.back(), QEvent::MouseButtonRelease, button, Qt::NoButton, modifiers);
        layout();
    };
    const auto grid_cells = [&](std::vector<int> steps) {
        std::vector<QQuickItem*> cells;
        for (const int step : steps) cells.push_back(ctx.named(QStringLiteral("step%1").arg(step)));
        return cells;
    };
    const auto rack_cells = [&](int row, std::vector<int> steps) {
        std::vector<QQuickItem*> cells;
        for (const int step : steps)
            cells.push_back(VerifyContext::child_named(ctx.named("stemRack"),
                                                       QStringLiteral("stemStep%1-%2").arg(row).arg(step)));
        return cells;
    };
    const auto light_only = [&](const std::set<int>& steps) {
        for (int step = 0; step < pattern.stepCount(); ++step) (void)pattern.setStep(step, steps.contains(step), entry_key);
        song.clearHistory();
        layout();
    };

    check(c.verifyClap(ctx.parser.value("clap-fixture")));
    check(c.engine() != nullptr && song.song().tracks.at(0).instrument.format == "CLAP");
    song.replace(painting_song(song.song().tracks.at(0).instrument));
    c.flushRecompile();
    // A slow tempo leaves silent blocks between two sixteenths (12000
    // samples a step, 9600 of note), so each hit is heard apart.
    c.setTempo(60.0);
    check(window->setProperty("view", "ALL"));
    song.selectTrack(drums);
    song.clearHistory();
    layout();
    check(pattern.stepCount() == 16 && steps_of(part_of(drums)).empty());
    {
        // The pointer resting on the grid, the hint line says how to paint.
        auto* grid = ctx.named("stepPaint");
        if (grid != nullptr)
            ctx.mouse_at(grid, QPointF(10, 10), QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        layout();
        auto* line = ctx.named("hintLine");
        const auto text = line != nullptr ? line->property("reading").toString() : QString();
        check(text.contains("DRAG paints") && text.contains("RIGHT-CLICK erases") &&
              !line->property("cutShort").toBool());
    }

    // ------------------------------- setStep writes a state, never a toggle
    check(pattern.setStep(9, true, entry_key) && !pattern.setStep(9, true, entry_key));
    check(pattern.setStep(9, false, entry_key) && !pattern.setStep(9, false, entry_key));
    check(!pattern.setStep(-1, true, entry_key) && !pattern.setStep(16, true, entry_key));
    check(!pattern.setStemStep(hats, 9, false, entry_key) && song.selectedTrack() == drums);
    song.clearHistory();
    check(steps_of(part_of(drums)).empty());

    // ---------------------------- a drag across empty steps lights each one
    // The history lists the step it was cleared at, then each one taken.
    const auto steps_of_history = [&] { return song.history().size() - 1; };
    check(steps_of_history() == 0);
    stroke(grid_cells({0, 1, 2, 3}), Qt::LeftButton);
    check(steps_of(part_of(drums)) == span(0, 3) && lit_in_grid() == span(0, 3));
    for (int step = 0; step < 4; ++step) {
        check(ctx.tracker_note(step) != "---" && !ctx.tracker_note(step).isEmpty());
        check(ctx.roll_draws(step));
        check(pattern.stepKey(step) == entry_key);
    }
    check(ctx.tracker_note(4) == "---" && !ctx.roll_draws(4));
    check(steps_of_history() == 1);
    // Heard through the production callback: four hits, one a step.
    c.releaseAudition();
    for (int block = 0; block < 8; ++block) (void)ctx.pump();
    c.seekToTick(0);
    c.togglePlayback();
    check(ctx.transport.playing());
    std::vector<int> onsets;
    bool sounding = false;
    for (int block = 0; block < 200; ++block) {
        const bool now = ctx.pump() > 0.1F;
        if (now && !sounding) onsets.push_back(block);
        sounding = now;
    }
    c.togglePlayback();
    std::cerr << "onsets at blocks";
    for (const int at : onsets) std::cerr << ' ' << at;
    std::cerr << '\n';
    check(onsets.size() == 4);
    for (std::size_t hit = 0; hit < onsets.size(); ++hit)
        check(std::abs(onsets[hit] - static_cast<int>(hit) * samples_per_step / frames_per_block) <= 1);
    check(song.undo());
    layout();
    check(steps_of(part_of(drums)).empty() && lit_in_grid().empty());
    ctx.reached("step painting: a drag across empty steps lights each one");

    // ---------------------- a drag that starts on a lit step clears its path
    light_only(span(0, 7));
    stroke(grid_cells({2, 3, 4, 5}), Qt::LeftButton);
    check(steps_of(part_of(drums)) == (std::set<int>{0, 1, 6, 7}) && lit_in_grid() == (std::set<int>{0, 1, 6, 7}));
    check(steps_of_history() == 1);
    ctx.reached("step painting: a drag that starts on a lit step clears what it crosses");

    // ------------------------------------------ a click still toggles one step
    light_only({});
    stroke(grid_cells({10}), Qt::LeftButton);
    check(steps_of(part_of(drums)) == std::set<int>{10} && lit_in_grid() == std::set<int>{10});
    stroke(grid_cells({10}), Qt::LeftButton);
    check(steps_of(part_of(drums)).empty() && lit_in_grid().empty());
    ctx.reached("step painting: a click still toggles one step");

    // ------------------------------------------------- the right button erases
    light_only({4, 5, 6, 7, 12});
    stroke(grid_cells({4}), Qt::RightButton);
    check(steps_of(part_of(drums)) == (std::set<int>{5, 6, 7, 12}));
    // A quick right drag that jumps from step 6 to step 8 clears step 7 too.
    stroke(grid_cells({5, 7}), Qt::RightButton);
    check(steps_of(part_of(drums)) == std::set<int>{12} && lit_in_grid() == std::set<int>{12});
    // The right button on a dark step lights nothing.
    stroke(grid_cells({0, 1}), Qt::RightButton);
    check(steps_of(part_of(drums)) == std::set<int>{12});
    ctx.reached("step painting: the right button erases");

    // ------------------------------------------------ the track list paints too
    light_only({12});
    const auto drums_before = steps_of(part_of(drums));
    stroke(rack_cells(hats, {0, 1, 2, 3}), Qt::LeftButton);
    check(song.selectedTrack() == hats && steps_of(part_of(hats)) == span(0, 3));
    check(steps_of(part_of(drums)) == drums_before);
    check(steps_of_history() == 1);
    {
        auto* cell = rack_cells(hats, {2}).front();
        check(cell != nullptr && cell->property("on").toBool());
    }
    stroke(rack_cells(hats, {1}), Qt::RightButton);
    check(steps_of(part_of(hats)) == (std::set<int>{0, 2, 3}) && steps_of(part_of(drums)) == drums_before);
    {
        auto* cell = rack_cells(hats, {1}).front();
        check(cell != nullptr && !cell->property("on").toBool());
    }
    check(ctx.save_screenshot());
    ctx.reached("step painting: the track list paints too");

    // ------------------------------------------ modifier clicks keep their meaning
    song.selectTrack(drums);
    pattern.selectStep(0);
    song.clearHistory();
    layout();
    const auto drums_untouched = steps_of(part_of(drums));
    stroke(grid_cells({8, 9}), Qt::LeftButton, Qt::ShiftModifier);
    check(pattern.selectedStep() == 8 && steps_of(part_of(drums)) == drums_untouched && !song.canUndo());
    // Ctrl takes the song to the step, in the pass of the pattern it is in.
    c.seekToTick(0);
    stroke(grid_cells({5, 6}), Qt::LeftButton, Qt::ControlModifier);
    check(std::lround(ctx.transport.tick()) == 5 * PatternModel::ticks_per_step);
    check(pattern.selectedStep() == 5 && steps_of(part_of(drums)) == drums_untouched && !song.canUndo());
    // The right button erases whatever is held with it: it neither seeks nor
    // selects, and on the track list it never lights a step.
    light_only({12, 13});
    stroke(grid_cells({12}), Qt::RightButton, Qt::ControlModifier);
    check(steps_of(part_of(drums)) == std::set<int>{13} && pattern.selectedStep() == 12);
    check(std::lround(ctx.transport.tick()) == 5 * PatternModel::ticks_per_step);
    stroke(rack_cells(hats, {9}), Qt::RightButton, Qt::ShiftModifier);
    check(!steps_of(part_of(hats)).contains(9));
    // On the track list they mean the same, on the row's own track: Shift
    // puts the cursor on HATS step 10 and Ctrl takes the song to DRUMS step
    // 7, and neither writes a note.
    song.clearHistory();
    const auto hats_untouched = steps_of(part_of(hats));
    stroke(rack_cells(hats, {9}), Qt::LeftButton, Qt::ShiftModifier);
    check(song.selectedTrack() == hats && pattern.selectedStep() == 9);
    check(steps_of(part_of(hats)) == hats_untouched && !song.canUndo());
    stroke(rack_cells(drums, {6}), Qt::LeftButton, Qt::ControlModifier);
    check(song.selectedTrack() == drums && pattern.selectedStep() == 6);
    check(std::lround(ctx.transport.tick()) == 6 * PatternModel::ticks_per_step);
    check(steps_of(part_of(drums)) == std::set<int>{13} && !song.canUndo());
    ctx.reached("step painting: modifier clicks keep their meaning");

    // ------------------------ a stroke stays on the pattern it began on
    // The song moves on to LONG under a held stroke, as FOLLOW opens the
    // next pattern while playing: the rest of the stroke paints nothing.
    light_only({});
    {
        std::vector<QPointF> points;
        for (auto* cell : grid_cells({0, 1, 2, 3}))
            if (cell != nullptr) points.push_back(cell->mapToScene(QPointF(cell->width() / 2, cell->height() / 2)));
        check(points.size() == 4);
        if (points.size() == 4) {
            auto* const scene = window->contentItem();
            ctx.mouse_at(scene, points[0], QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
            ctx.mouse_at(scene, points[1], QEvent::MouseMove, Qt::NoButton, Qt::LeftButton);
            song.selectSection(1);
            layout();
            ctx.mouse_at(scene, points[2], QEvent::MouseMove, Qt::NoButton, Qt::LeftButton);
            ctx.mouse_at(scene, points[3], QEvent::MouseMove, Qt::NoButton, Qt::LeftButton);
            ctx.mouse_at(scene, points[3], QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
            layout();
        }
    }
    const auto part_in = [&](int section, int track) -> const blokkily::Pattern& {
        return song.song().patterns.at(static_cast<std::size_t>(song.partOf(section, track))).pattern;
    };
    check(steps_of(part_in(0, drums)) == span(0, 1));
    check(steps_of(part_in(1, drums)).empty());
    check(steps_of_history() == 1);
    check(song.undo());
    check(steps_of(part_in(0, drums)).empty());
    ctx.reached("step painting: a stroke stays on the pattern it began on");

    // ------------------------------- a scrolled grid paints the steps in view
    song.selectSection(1);
    song.selectTrack(drums);
    layout();
    auto* const grid = ctx.named("stepGrid");
    check(pattern.stepCount() == 128 && grid != nullptr && grid->property("maxScroll").toDouble() > 0);
    if (grid != nullptr) grid->setProperty("scrollX", grid->property("maxScroll"));
    layout();
    check(grid != nullptr && grid->property("scrollX").toDouble() > 0);
    stroke(grid_cells({120, 121, 122, 123}), Qt::LeftButton);
    check(steps_of(part_of(drums)) == span(120, 123));
    stroke(rack_cells(hats, {124, 125, 126, 127}), Qt::LeftButton);
    check(steps_of(part_of(hats)) == span(124, 127) && steps_of(part_of(drums)) == span(120, 123));
    ctx.reached("step painting: a scrolled grid paints the steps in view");

    ctx.finish(" | grid and track list painted by drag");
}

[[maybe_unused]] const bool registered = register_scenario("step_painting", run_step_painting);

} // namespace
} // namespace blokkily::verify
