// features/clip_drag_and_copy.feature, the scenarios run by bdd_clip_keys
// (`--scenario clip_keys`): a clip clicked on the rendered arrangement is
// outlined as chosen, and Delete, Ctrl+D, Alt+Left/Right and Escape, typed at
// the window, act on it rather than on a step of its pattern. What the run
// Ctrl+D builds sounds like is read back from a bounce through the CLAP
// fixture (0.25 DC while a note is held).
#include "verify/harness.hpp"

#include "blokkily/audio/wave_file.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <source_location>
#include <string>
#include <vector>

namespace blokkily::verify {
namespace {

// 120 BPM in 4/4 at 48 kHz: two seconds a bar.
constexpr std::size_t bar_samples = 96000;
constexpr int lead = 0;
constexpr int drums = 1;

blokkily::Trigger note_at(blokkily::Tick start, int key) {
    blokkily::Trigger trigger;
    trigger.start = start;
    trigger.duration = 240;
    trigger.musical_data = blokkily::Note{static_cast<std::int16_t>(key), 1.0F, 0.0F};
    return trigger;
}

// A two-bar RIFF on the lead, with a note on its first step and its fifth,
// at bar 3. The drums play a one-bar HIT at bars 1 and 2, and again at bar
// 10, so a bounce runs on past bar 9.
blokkily::Song clip_keys_song() {
    blokkily::Song song;
    song.patterns.clear();
    song.sections.clear();
    song.tracks = {blokkily::Track{}, blokkily::Track{}};
    song.tracks[lead].name = "LEAD";
    song.tracks[drums].name = "DRUMS";
    const auto riff = *song.part(song.add_section("RIFF", 3840, 480), lead);
    (void)song.patterns[riff].pattern.add(note_at(0, 60));
    (void)song.patterns[riff].pattern.add(note_at(480, 67));
    const auto hit = *song.part(song.add_section("HIT", 1920, 480), drums);
    (void)song.patterns[hit].pattern.add(note_at(0, 36));
    song.clips = {{lead, riff, 2 * 1920, 1}, {drums, hit, 0, 1}, {drums, hit, 1920, 1}, {drums, hit, 9 * 1920, 1}};
    return song;
}

void run_clip_keys(VerifyContext& ctx) {
    auto& c = ctx.controller;
    auto& song = ctx.song;
    auto& pattern = ctx.pattern;
    auto* const window = ctx.window;
    const auto check = [&](bool ok, std::source_location loc = std::source_location::current()) {
        if (!ok) std::cerr << "clip keys failed at " << loc.line() << '\n';
        ctx.check(ok);
    };
    // The arrangement answers a press after it, through Qt.callLater.
    const auto layout = [&] {
        VerifyContext::settle(20);
        QCoreApplication::processEvents();
        (void)window->grabWindow();
    };
    const auto cell = [&](int track, int bar) {
        return ctx.named(QStringLiteral("clip%1-%2").arg(track).arg(bar));
    };
    const auto click_clip = [&](int track, int bar) {
        auto* item = cell(track, bar);
        check(item != nullptr);
        if (item != nullptr) ctx.click_at(item, {item->width() / 2, item->height() / 2}, Qt::LeftButton);
        layout();
    };
    const auto press = [&](Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        ctx.chord_key(key, modifiers);
        c.flushRecompile();
        layout();
    };
    const auto starts_at = [&](int track, int bar) {
        const auto start = song.barStart(bar);
        return std::count_if(song.song().clips.begin(), song.song().clips.end(), [&](const blokkily::Clip& clip) {
                   return clip.track == static_cast<std::size_t>(track) && clip.start == start;
               }) == 1;
    };
    const auto clips_on = [&](int track) {
        return std::count_if(song.song().clips.begin(), song.song().clips.end(),
                             [&](const blokkily::Clip& clip) { return clip.track == static_cast<std::size_t>(track); });
    };
    const auto chosen_at = [&](int track, int start_bar) {
        const auto chosen = song.chosenClip();
        return chosen.value("track").toInt() == track && chosen.value("startBar").toInt() == start_bar &&
               chosen.contains("bars");
    };
    // Every cell of the arrangement drawn as chosen, as {track, bar} pairs.
    const auto outlined = [&] {
        std::vector<std::pair<int, int>> marked;
        for (int track = 0; track < song.trackCount(); ++track)
            for (int bar = 0; bar < song.bars(); ++bar) {
                auto* mark = ctx.named(QStringLiteral("chosenClipMark%1-%2").arg(track).arg(bar));
                if (mark != nullptr && mark->isVisible()) marked.emplace_back(track, bar);
            }
        return marked;
    };
    // The lead's part of the RIFF, wherever the song filed it.
    std::size_t riff = 0;
    const auto riff_has_note_on = [&](int step) {
        const auto notes = song.song().patterns.at(riff).pattern.events();
        return std::any_of(notes.begin(), notes.end(),
                           [&](const blokkily::Trigger& trigger) { return trigger.start == step * 120; });
    };

    check(c.verifyClap(ctx.parser.value("clap-fixture")));
    check(c.engine() != nullptr && song.song().tracks.at(0).instrument.format == "CLAP");
    {
        const auto synth = song.song().tracks.at(0).instrument;
        auto session = clip_keys_song();
        for (auto& track : session.tracks) track.instrument = synth;
        song.replace(std::move(session));
        c.flushRecompile();
        for (const auto& clip : song.song().clips)
            if (clip.track == static_cast<std::size_t>(lead)) riff = clip.pattern;
    }
    c.setTempo(120.0);
    check(window->setProperty("view", "ALL"));
    c.seekToBar(0);
    // The step cursor on the riff's first note: a Delete that still went to
    // the step would take that note away.
    song.selectTrack(lead);
    pattern.selectStep(0);
    layout();
    check(song.chosenClip().isEmpty() && outlined().empty());

    // ------------------------------------------------ a click chooses a clip
    const auto steps_before_choosing = song.history().size();
    click_clip(lead, 2);
    check(chosen_at(lead, 2) && song.chosenClip().value("bars").toInt() == 2);
    check((outlined() == std::vector<std::pair<int, int>>{{lead, 2}, {lead, 3}}));
    check(VerifyContext::usable(ctx.named("chosenClipMark0-2"), 20, 14));
    check(song.history().size() == steps_before_choosing);
    {
        // The pointer resting on the lanes, the hint line names the keys the
        // chosen clip answers, in full at the window's size.
        auto* clip = ctx.named(QStringLiteral("clip%1-2").arg(lead));
        if (clip != nullptr)
            ctx.mouse_at(clip, QPointF(clip->width() / 2, clip->height() / 2), QEvent::MouseMove,
                         Qt::NoButton, Qt::NoButton);
        layout();
        auto* line = ctx.named("hintLine");
        const auto text = line != nullptr ? line->property("reading").toString() : QString();
        check(text.contains("CTRL+D repeats") && text.contains("DEL removes") && text.contains("ALT+") &&
              !line->property("cutShort").toBool());
    }
    ctx.reached("clip keys: a clicked clip is drawn as chosen");

    // --------------------------------------- Delete removes the chosen clip
    check(pattern.selectedStep() == 0 && riff_has_note_on(0));
    press(Qt::Key_Delete);
    check(!song.hasClip(lead, 2) && riff_has_note_on(0) && riff_has_note_on(4));
    check(song.chosenClip().isEmpty() && outlined().empty());
    press(Qt::Key_Z, Qt::ControlModifier);
    check(starts_at(lead, 2) && clips_on(lead) == 1);
    ctx.reached("clip keys: Delete removes the chosen clip, not a step of its pattern");

    // ------------------------------------ Ctrl+D lays it out after itself
    click_clip(lead, 3);
    check(chosen_at(lead, 2));
    press(Qt::Key_D, Qt::ControlModifier);
    check(starts_at(lead, 4) && chosen_at(lead, 4));
    press(Qt::Key_D, Qt::ControlModifier);
    check(starts_at(lead, 2) && starts_at(lead, 4) && starts_at(lead, 6) && clips_on(lead) == 3);
    check(chosen_at(lead, 6) && (outlined() == std::vector<std::pair<int, int>>{{lead, 6}, {lead, 7}}));
    for (const auto& clip : song.song().clips)
        if (clip.track == static_cast<std::size_t>(lead)) check(clip.pattern == riff);
    check(ctx.save_screenshot());

    const QString export_path = ctx.parser.value("export");
    check(!export_path.isEmpty() && c.exportAudioFile(export_path, "FLOAT32"));
    std::string error;
    const auto wave = blokkily::read_wave(export_path.toStdString(), &error);
    check(wave.has_value() && wave->channels == 2 && wave->frames >= 10 * bar_samples);
    if (wave.has_value() && wave->frames >= 10 * bar_samples) {
        const auto peak = [&](std::size_t at, std::size_t length) {
            float loudest = 0.0F;
            for (std::size_t frame = at; frame < at + length; ++frame)
                loudest = std::max(loudest, std::abs(wave->interleaved[frame * 2]));
            return loudest;
        };
        for (const std::size_t bar : {2U, 4U, 6U}) check(peak(bar * bar_samples, 3000) > 0.05F);
        // Between the run's notes, and the whole of bar 9, nothing sounds.
        for (const std::size_t bar : {3U, 5U, 7U}) check(peak(bar * bar_samples, 3000) < 1e-3F);
        check(peak(8 * bar_samples, bar_samples) < 1e-3F);
    }
    press(Qt::Key_Z, Qt::ControlModifier);
    press(Qt::Key_Z, Qt::ControlModifier);
    check(starts_at(lead, 2) && clips_on(lead) == 1);
    // The chosen copy went with its undo.
    check(song.chosenClip().isEmpty() && outlined().empty());
    ctx.reached("clip keys: Ctrl+D lays the chosen clip out again after itself");

    // ------------------------------------------- Ctrl+D with no room says so
    click_clip(drums, 0);
    check(chosen_at(drums, 0));
    const auto drum_clips = clips_on(drums);
    press(Qt::Key_D, Qt::ControlModifier);
    check(clips_on(drums) == drum_clips && starts_at(drums, 0) && starts_at(drums, 1) && chosen_at(drums, 0));
    {
        const auto notices = c.notices();
        const auto last = notices.isEmpty() ? QVariantMap{} : notices.back().toMap();
        check(last.value("level").toString() == "warning" && last.value("text").toString().contains("DRUMS"));
    }
    ctx.reached("clip keys: Ctrl+D with no room says so");

    // ------------------------ the choice follows its track; undo lets it go
    // The choice goes with its track when the track moves. Undo renumbers
    // the tracks without saying where each went, so it lets go rather than
    // name the lead's clip that then sits on the same track and bar.
    check(song.copyClip(lead, 2, 0));
    song.chooseClip(drums, 0);
    check(song.moveTrack(drums, lead));
    check(chosen_at(lead, 0) && song.chosenClip().value("bars").toInt() == 1);
    song.undo();
    layout();
    check(starts_at(lead, 0) && song.chosenClip().isEmpty());
    song.undo();
    layout();
    check(clips_on(lead) == 1);
    ctx.reached("clip keys: the choice follows its track, and undoing the move lets it go");

    // ---------------------------------------- Alt+Right moves it a bar
    click_clip(lead, 2);
    press(Qt::Key_Right, Qt::AltModifier);
    check(starts_at(lead, 3) && !starts_at(lead, 2) && chosen_at(lead, 3));
    check((outlined() == std::vector<std::pair<int, int>>{{lead, 3}, {lead, 4}}));
    check(song.copyClip(lead, 3, 5));
    song.chooseClip(lead, 3);
    layout();
    press(Qt::Key_Right, Qt::AltModifier);
    check(starts_at(lead, 3) && starts_at(lead, 5) && chosen_at(lead, 3));
    press(Qt::Key_Left, Qt::AltModifier);
    check(starts_at(lead, 2) && chosen_at(lead, 2));
    song.undo();
    song.undo();
    song.undo();
    layout();
    check(starts_at(lead, 2) && clips_on(lead) == 1);
    ctx.reached("clip keys: Alt+Right moves the chosen clip a bar");

    // --------------------- a press in an editor hands the keys back to the step
    click_clip(lead, 2);
    check(chosen_at(lead, 2));
    {
        auto* step = ctx.named("step4");
        check(step != nullptr);
        if (step != nullptr)
            ctx.click_at(step, {step->width() / 2, step->height() / 2}, Qt::LeftButton, Qt::ShiftModifier);
        layout();
    }
    check(pattern.selectedStep() == 4 && song.chosenClip().isEmpty());
    press(Qt::Key_Delete);
    check(!riff_has_note_on(4) && riff_has_note_on(0) && starts_at(lead, 2));
    press(Qt::Key_Z, Qt::ControlModifier);
    check(riff_has_note_on(4));

    click_clip(lead, 2);
    check(chosen_at(lead, 2));
    const auto steps_before_escape = song.history().size();
    const auto clips_before_escape = song.song().clips.size();
    press(Qt::Key_Escape);
    check(song.chosenClip().isEmpty() && outlined().empty());
    check(song.history().size() == steps_before_escape && song.song().clips.size() == clips_before_escape);
    ctx.reached("clip keys: a press in an editor hands the keys back to the step");

    // ----------- the playhead moving into a shorter part keeps the choice
    // A seek opens the part under the playhead on the selected track
    // (FOLLOW), and a shorter part pulls the step cursor back inside it.
    // That is not the producer's press, so the clip stays chosen and Delete
    // still removes the clip rather than a step of the part now open.
    const int riff_section = static_cast<int>(song.song().patterns.at(riff).section);
    song.selectSection(1 - riff_section);
    song.placeClip(lead, 8);
    song.selectSection(riff_section);
    pattern.selectStep(20);
    click_clip(lead, 2);
    check(chosen_at(lead, 2));
    c.seekToBar(8);
    layout();
    check(song.currentPattern() != static_cast<int>(riff) && pattern.selectedStep() < 16);
    check(chosen_at(lead, 2) && (outlined() == std::vector<std::pair<int, int>>{{lead, 2}, {lead, 3}}));
    press(Qt::Key_Delete);
    check(!song.hasClip(lead, 2) && starts_at(lead, 8));
    press(Qt::Key_Z, Qt::ControlModifier);
    check(starts_at(lead, 2));
    ctx.reached("clip keys: the playhead moving into a shorter part keeps the choice");

    // ------------------------ a press that places a clip chooses that clip
    // The clip just placed is the one Delete and Ctrl+D then act on, not the
    // clip chosen before it.
    click_clip(lead, 2);
    check(chosen_at(lead, 2));
    {
        auto* empty = cell(lead, 9);
        check(empty != nullptr && !song.hasClip(lead, 9));
        if (empty != nullptr)
            ctx.click_at(empty, {empty->width() / 2, empty->height() / 2}, Qt::LeftButton, Qt::ControlModifier);
        layout();
    }
    // The open part is the two-bar RIFF, so the clip placed covers bars 10
    // and 11.
    check(starts_at(lead, 9) && chosen_at(lead, 9));
    check((outlined() == std::vector<std::pair<int, int>>{{lead, 9}, {lead, 10}}));
    press(Qt::Key_Delete);
    check(!song.hasClip(lead, 9) && starts_at(lead, 2) && song.chosenClip().isEmpty());
    ctx.reached("clip keys: a press that places a clip chooses that clip");

    // -------------------- notes chosen after a clip take the keys from it
    // What was chosen last answers the keys: Ctrl+A chooses the open part's
    // notes, so Delete removes those and leaves the clip on its bars.
    click_clip(lead, 2);
    check(chosen_at(lead, 2));
    press(Qt::Key_A, Qt::ControlModifier);
    check(pattern.noteSelectionCount() > 1 && song.chosenClip().isEmpty() && outlined().empty());
    press(Qt::Key_Delete);
    check(starts_at(lead, 2) && pattern.selectAllNotes() == 0);
    press(Qt::Key_Z, Qt::ControlModifier);
    check(starts_at(lead, 2) && pattern.selectAllNotes() > 1);
    pattern.clearNoteSelection();
    ctx.reached("clip keys: notes chosen after a clip take the keys from it");
    ctx.finish(" | run of " + std::to_string(clips_on(lead)) + " lead clip(s)");
}

[[maybe_unused]] const bool registered = register_scenario("clip_keys", run_clip_keys);

} // namespace
} // namespace blokkily::verify
