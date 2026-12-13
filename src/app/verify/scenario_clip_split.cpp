// features/clip_split_and_join.feature, the scenarios run by bdd_clip_split
// (`--scenario clip_split`): Ctrl+E, Ctrl+J, Ctrl+Shift+L and Ctrl+Shift+R,
// typed at the real window, split, join and loop clips and open the bounce
// dialog. That a split sounds the same is read back from bounces written
// through the CLAP fixture (0.25 DC while a note is held) and compared
// sample for sample; the loop is played through the production render
// callback by the deterministic buffer pump.
#include "verify/harness.hpp"

#include "blokkily/audio/song_engine.hpp"
#include "blokkily/audio/wave_file.hpp"

#include <QCoreApplication>
#include <QFileInfo>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <source_location>
#include <string>
#include <vector>

namespace blokkily::verify {
namespace {

// 120 BPM in 4/4 at 48 kHz: two seconds a bar.
constexpr std::size_t bar_samples = 96000;
constexpr blokkily::Tick bar_ticks = 1920;
constexpr int lead = 0;
constexpr int bass = 1;
constexpr int keys = 2;

blokkily::Trigger note_at(blokkily::Tick start, int key) {
    blokkily::Trigger trigger;
    trigger.start = start;
    trigger.duration = 240;
    trigger.musical_data = blokkily::Note{static_cast<std::int16_t>(key), 1.0F, 0.0F};
    return trigger;
}

// One pattern of `bars` on `track`, as that track's part of a section of
// its own, with a note at each tick of `notes`.
std::size_t part_with_notes(blokkily::Song& song, const char* name, int bars, int track,
                            std::initializer_list<blokkily::Tick> notes) {
    const auto part = *song.part(song.add_section(name, bars * bar_ticks, 480), static_cast<std::size_t>(track));
    for (const auto at : notes) (void)song.patterns[part].pattern.add(note_at(at, 60));
    return part;
}

// LEAD plays PULSE, one bar with notes on beats 1 and 3, from bar 1 with 8
// repeats. BASS plays the two-bar RISE, a note at its start and one in its
// second bar, from bar 1 with 2 repeats. KEYS plays VERSE at bar 1, CHORUS
// at bar 2, the two-bar HOOK at bar 3, and VERSE again at bar 10, so a
// bounce runs on past bar 9.
blokkily::Song clip_split_song() {
    blokkily::Song song;
    song.patterns.clear();
    song.sections.clear();
    song.tracks = {blokkily::Track{}, blokkily::Track{}, blokkily::Track{}};
    song.tracks[lead].name = "LEAD";
    song.tracks[bass].name = "BASS";
    song.tracks[keys].name = "KEYS";
    const auto pulse = part_with_notes(song, "PULSE", 1, lead, {0, 960});
    const auto rise = part_with_notes(song, "RISE", 2, bass, {0, bar_ticks + 480});
    const auto verse = part_with_notes(song, "VERSE", 1, keys, {0});
    const auto chorus = part_with_notes(song, "CHORUS", 1, keys, {480});
    const auto hook = part_with_notes(song, "HOOK", 2, keys, {0});
    song.clips = {{lead, pulse, 0, 8},
                  {bass, rise, 0, 2},
                  {keys, verse, 0, 1},
                  {keys, chorus, bar_ticks, 1},
                  {keys, hook, 2 * bar_ticks, 1},
                  {keys, verse, 9 * bar_ticks, 1}};
    return song;
}

void run_clip_split(VerifyContext& ctx) {
    auto& c = ctx.controller;
    auto& song = ctx.song;
    auto* const window = ctx.window;
    const auto check = [&](bool ok, std::source_location loc = std::source_location::current()) {
        if (!ok) std::cerr << "clip split failed at " << loc.line() << '\n';
        ctx.check(ok);
    };
    // The arrangement answers a press after it, through Qt.callLater.
    const auto layout = [&] {
        VerifyContext::settle(20);
        QCoreApplication::processEvents();
        (void)window->grabWindow();
    };
    const auto click_clip = [&](int track, int bar) {
        auto* item = ctx.named(QStringLiteral("clip%1-%2").arg(track).arg(bar));
        check(item != nullptr);
        if (item != nullptr) ctx.click_at(item, {item->width() / 2, item->height() / 2}, Qt::LeftButton);
        layout();
    };
    const auto press = [&](Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        ctx.chord_key(key, modifiers);
        c.flushRecompile();
        layout();
    };
    const auto put_playhead = [&](int bar) {
        c.seekToBar(bar);
        layout();
    };
    // The clips of a track that play, in time order.
    const auto lane = [&](int track) {
        std::vector<blokkily::Clip> clips;
        for (const auto& clip : song.song().clips)
            if (clip.track == static_cast<std::size_t>(track) && !clip.comped_out) clips.push_back(clip);
        std::sort(clips.begin(), clips.end(), [](const auto& a, const auto& b) { return a.start < b.start; });
        return clips;
    };
    const auto starts_of = [&](int track) {
        std::vector<int> bars;
        for (const auto& clip : lane(track)) bars.push_back(song.barAt(clip.start));
        return bars;
    };
    const auto bars_of = [&](const blokkily::Clip& clip) {
        return clip.span(song.song().patterns.at(clip.pattern).pattern.length()) / bar_ticks;
    };
    const auto chosen_at = [&](int track, int start_bar, int bars) {
        const auto chosen = song.chosenClip();
        return chosen.value("track").toInt() == track && chosen.value("startBar").toInt() == start_bar &&
               chosen.value("bars").toInt() == bars;
    };
    const auto seam_at = [&](int track, int bar) {
        auto* seam = ctx.named(QStringLiteral("clipSeam%1-%2").arg(track).arg(bar));
        return seam != nullptr && seam->isVisible() && seam->width() >= 2 && seam->height() >= 14;
    };
    const auto last_notice = [&] {
        const auto notices = c.notices();
        return notices.isEmpty() ? QVariantMap{} : notices.back().toMap();
    };
    // A bounce of the whole arrangement, read back from the file it wrote:
    // its left channel, or nothing when it could not be written or read.
    const QString artifacts = QFileInfo(ctx.parser.value("export")).path();
    const auto bounce = [&](const QString& name) {
        const QString path = name.isEmpty() ? ctx.parser.value("export")
                                            : artifacts + QStringLiteral("/clip-split-%1.wav").arg(name);
        std::vector<float> left;
        if (!c.exportAudioFile(path, "FLOAT32")) return left;
        std::string error;
        const auto wave = blokkily::read_wave(path.toStdString(), &error);
        if (!wave || wave->channels != 2) return left;
        left.resize(static_cast<std::size_t>(wave->frames));
        for (std::size_t frame = 0; frame < left.size(); ++frame) left[frame] = wave->interleaved[frame * 2];
        return left;
    };
    const auto peak = [](const std::vector<float>& samples, std::size_t at, std::size_t length) {
        float loudest = 0.0F;
        for (std::size_t frame = at; frame < std::min(samples.size(), at + length); ++frame)
            loudest = std::max(loudest, std::abs(samples[frame]));
        return loudest;
    };
    const auto ten_bars = [](const std::vector<float>& samples) { return samples.size() >= 10 * bar_samples; };

    check(c.verifyClap(ctx.parser.value("clap-fixture")));
    check(c.engine() != nullptr && song.song().tracks.at(0).instrument.format == "CLAP");
    {
        const auto synth = song.song().tracks.at(0).instrument;
        auto session = clip_split_song();
        for (auto& track : session.tracks) track.instrument = synth;
        song.replace(std::move(session));
        c.flushRecompile();
    }
    c.setTempo(120.0);
    check(window->setProperty("view", "ALL"));
    song.selectTrack(lead);
    put_playhead(4);
    check(lane(lead).size() == 1 && !seam_at(lead, 4));
    // Clips that merely sit end to end are already told apart.
    check(seam_at(keys, 1) && seam_at(keys, 2) && !seam_at(keys, 0) && !seam_at(keys, 9));

    // ------------------------------------ Ctrl+E splits, sounding the same
    const auto unsplit = bounce("before");
    check(ten_bars(unsplit));
    // A click on a clip also puts the playhead on the clicked bar, so a
    // click where the cut should go, then Ctrl+E, is the whole gesture.
    click_clip(lead, 4);
    check(chosen_at(lead, 0, 8) && ctx.transport.bar() == 4);
    const auto steps_before_split = song.history().size();
    press(Qt::Key_E, Qt::ControlModifier);
    check(song.history().size() == steps_before_split + 1);
    check((starts_of(lead) == std::vector<int>{0, 4}));
    for (const auto& clip : lane(lead)) check(bars_of(clip) == 4 && clip.pattern == lane(lead).front().pattern);
    check(seam_at(lead, 4) && !seam_at(lead, 3) && !seam_at(lead, 5));
    check(chosen_at(lead, 4, 4));
    check(VerifyContext::usable(ctx.named("chosenClipMark0-4"), 20, 14));
    const auto split = bounce("after");
    check(ten_bars(split) && split == unsplit);
    press(Qt::Key_Z, Qt::ControlModifier);
    check(lane(lead).size() == 1 && lane(lead).front().repeats == 8 && lane(lead).front().length == 0 &&
          lane(lead).front().offset == 0 && !seam_at(lead, 4));
    ctx.reached("clip split: Ctrl+E splits a clip and the song sounds the same");

    // ------------------------------------ a piece removed leaves a gap
    press(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    check((starts_of(lead) == std::vector<int>{0, 4}));
    click_clip(lead, 6);
    check(chosen_at(lead, 4, 4));
    press(Qt::Key_Delete);
    check((starts_of(lead) == std::vector<int>{0}));
    {
        const auto gap = bounce("gap");
        check(ten_bars(gap));
        for (const std::size_t bar : {0U, 1U, 2U, 3U}) check(peak(gap, bar * bar_samples, 3000) > 0.05F);
        check(peak(gap, 4 * bar_samples, 4 * bar_samples) < 1e-3F);
    }
    press(Qt::Key_Z, Qt::ControlModifier);
    check((starts_of(lead) == std::vector<int>{0, 4}));
    ctx.reached("clip split: a split piece can be removed to leave a gap");

    // ------------------------------------ Ctrl+J joins them back
    click_clip(lead, 1);
    check(chosen_at(lead, 0, 4));
    press(Qt::Key_J, Qt::ControlModifier);
    check(lane(lead).size() == 1 && lane(lead).front().repeats == 8 && lane(lead).front().length == 0 &&
          lane(lead).front().offset == 0 && chosen_at(lead, 0, 8) && !seam_at(lead, 4));
    check(bounce("joined") == unsplit);
    // A run laid out by Ctrl+D joins into whole repeats.
    click_clip(keys, 9);
    press(Qt::Key_D, Qt::ControlModifier);
    check((starts_of(keys) == std::vector<int>{0, 1, 2, 9, 10}) && seam_at(keys, 10));
    click_clip(keys, 9);
    press(Qt::Key_J, Qt::ControlModifier);
    check((starts_of(keys) == std::vector<int>{0, 1, 2, 9}) && lane(keys).back().repeats == 2 &&
          lane(keys).back().length == 0 && chosen_at(keys, 9, 2) && !seam_at(keys, 10));
    press(Qt::Key_Z, Qt::ControlModifier);
    press(Qt::Key_Z, Qt::ControlModifier);
    check((starts_of(keys) == std::vector<int>{0, 1, 2, 9}) && lane(keys).back().repeats == 1);
    ctx.reached("clip split: Ctrl+J joins the pieces back");

    // ------------------------------------ different patterns stay apart
    click_clip(keys, 0);
    check(chosen_at(keys, 0, 1));
    const auto steps_before_refusal = song.history().size();
    press(Qt::Key_J, Qt::ControlModifier);
    check((starts_of(keys) == std::vector<int>{0, 1, 2, 9}) && song.history().size() == steps_before_refusal);
    check(last_notice().value("level").toString() == "warning" &&
          last_notice().value("text").toString().contains("same pattern"));
    ctx.reached("clip split: clips of different patterns do not join");

    // ------------------------------------ a split mid-pattern
    press(Qt::Key_Escape);
    check(song.chosenClip().isEmpty());
    song.selectTrack(bass);
    put_playhead(1);
    const auto before_mid = bounce("before-mid");
    press(Qt::Key_E, Qt::ControlModifier);
    check((starts_of(bass) == std::vector<int>{0, 1}) && seam_at(bass, 1));
    check(lane(bass).back().offset == bar_ticks && lane(bass).back().span(2 * bar_ticks) == 3 * bar_ticks);
    check(chosen_at(bass, 1, 3));
    check(ten_bars(before_mid) && bounce("after-mid") == before_mid);
    ctx.reached("clip split: a split mid-pattern keeps playing from where it was");

    // ------------------------------------ Ctrl+J straight after Ctrl+E
    // The split chose the piece from the cut on, which nothing continues;
    // Ctrl+J joins it back to the piece it was cut from.
    press(Qt::Key_J, Qt::ControlModifier);
    check(lane(bass).size() == 1 && lane(bass).front().repeats == 2 && lane(bass).front().length == 0 &&
          chosen_at(bass, 0, 4) && !seam_at(bass, 1));
    check(bounce("rejoined-mid") == before_mid);
    press(Qt::Key_Z, Qt::ControlModifier);
    check((starts_of(bass) == std::vector<int>{0, 1}));
    ctx.reached("clip split: Ctrl+J straight after Ctrl+E puts the clip back");

    // ------------------------------------ no clip under the playhead
    press(Qt::Key_Escape);
    song.selectTrack(keys);
    put_playhead(5);
    const auto clips_before = song.song().clips.size();
    press(Qt::Key_E, Qt::ControlModifier);
    check(song.song().clips.size() == clips_before);
    check(last_notice().value("level").toString() == "warning" &&
          last_notice().value("text").toString().contains("KEYS"));
    // A chosen clip is what Ctrl+E cuts, even with the playhead in another
    // clip of its lane: HOOK is left whole, and the notice names the choice.
    click_clip(keys, 9);
    put_playhead(2);
    press(Qt::Key_E, Qt::ControlModifier);
    check(song.song().clips.size() == clips_before && chosen_at(keys, 9, 1));
    check(last_notice().value("level").toString() == "warning" &&
          last_notice().value("text").toString().contains("chosen clip"));
    press(Qt::Key_Escape);
    ctx.reached("clip split: Ctrl+E with the playhead outside every clip says so");

    // ------------------------------------ cuts fall on bar lines inside
    // A click puts the playhead on the clicked bar: HOOK's first bar, then
    // CHORUS, which is one bar long. Neither splits, and each says what would.
    const auto steps_before_bar_lines = song.history().size();
    click_clip(keys, 2);
    press(Qt::Key_E, Qt::ControlModifier);
    check(song.song().clips.size() == clips_before && song.history().size() == steps_before_bar_lines);
    check(last_notice().value("text").toString().contains("first bar"));
    click_clip(keys, 1);
    press(Qt::Key_E, Qt::ControlModifier);
    check(song.song().clips.size() == clips_before && song.history().size() == steps_before_bar_lines);
    check(last_notice().value("text").toString().contains("one-bar"));
    press(Qt::Key_Escape);
    ctx.reached("clip split: a clip's first bar and a one-bar clip do not split");

    // ------------------------------------ Ctrl+Shift+L loops the clip
    click_clip(keys, 3);
    check(chosen_at(keys, 2, 2) && !song.loopEnabled());
    const auto steps_before_loop = song.history().size();
    press(Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
    check(song.loopEnabled() && song.loopStartBar() == 2 && song.loopEndBar() == 4);
    check(song.history().size() == steps_before_loop);
    for (const int bar : {2, 3}) {
        auto* ruler = ctx.named(QStringLiteral("rulerBar%1").arg(bar));
        check(ruler != nullptr && ruler->property("inLoop").toBool());
    }
    for (const int bar : {1, 4}) {
        auto* ruler = ctx.named(QStringLiteral("rulerBar%1").arg(bar));
        check(ruler == nullptr || !ruler->property("inLoop").toBool());
    }
    {
        put_playhead(2);
        c.togglePlayback();
        check(ctx.transport.playing());
        // A little over three bars of 1024-frame blocks: the playhead must
        // come round to bar 3 again without ever reaching bar 5.
        std::vector<float> heard;
        std::vector<float> block(2048, 0.0F);
        int furthest = 0;
        bool came_round = false;
        int was = -1;
        for (int pumped = 0; pumped < 300; ++pumped) {
            c.flushRecompile();
            std::fill(block.begin(), block.end(), 0.0F);
            if (ctx.output == nullptr || !ctx.output->pump(block)) break;
            for (std::size_t frame = 0; frame < 1024; ++frame) heard.push_back(block[frame * 2]);
            const int at = static_cast<int>(c.engine()->sample_position() / bar_samples);
            furthest = std::max(furthest, at);
            if (was == 3 && at == 2) came_round = true;
            was = at;
        }
        c.togglePlayback();
        (void)ctx.pump();
        check(came_round && furthest == 3);
        // HOOK's note at bar 3 on each pass; VERSE's at bar 10 never.
        check(peak(heard, 0, 3000) > 0.05F && peak(heard, 2 * bar_samples, 3000) > 0.05F);
        check(peak(heard, 20000, 3000) < 1e-3F);
    }
    press(Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
    check(!song.loopEnabled());
    // LOOP and the takes' SPLIT name the keys that do the same to a clip.
    for (const auto* chip : {"loopButton", "splitTakesButton"}) {
        auto* item = ctx.named(chip);
        check(item != nullptr && item->property("hint").toString().contains(
                                     chip == std::string("loopButton") ? "Ctrl+Shift+L" : "Ctrl+E"));
    }
    ctx.reached("clip split: Ctrl+Shift+L loops the chosen clip");

    // ------------------------------------ with nothing chosen, the bar
    press(Qt::Key_Escape);
    put_playhead(6);
    press(Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
    check(song.loopEnabled() && song.loopStartBar() == 6 && song.loopEndBar() == 7);
    press(Qt::Key_L, Qt::ControlModifier | Qt::ShiftModifier);
    check(!song.loopEnabled());
    ctx.reached("clip split: Ctrl+Shift+L with nothing chosen loops the playhead's bar");

    // ------------------------------------ BOUNCE is on Ctrl+Shift+R
    auto* const export_dialog = window->findChild<QObject*>(QStringLiteral("exportDialog"));
    const auto bounce_dialog_open = [&] {
        return export_dialog != nullptr && export_dialog->property("visible").toBool();
    };
    check(export_dialog != nullptr && !bounce_dialog_open());
    press(Qt::Key_R, Qt::ControlModifier | Qt::ShiftModifier);
    check(bounce_dialog_open());
    if (export_dialog != nullptr) QMetaObject::invokeMethod(export_dialog, "reject");
    // The dialog took the window's activation with it; a producer's next key
    // goes to the window again.
    window->requestActivate();
    layout();
    {
        auto* chip = ctx.named(QStringLiteral("exportButton"));
        check(chip != nullptr && chip->property("hint").toString().contains("Ctrl+Shift+R"));
    }
    // Ctrl+E, with nothing chosen and the playhead in LEAD's bar 5, splits
    // there rather than opening the dialog.
    press(Qt::Key_Escape);
    song.selectTrack(lead);
    put_playhead(4);
    press(Qt::Key_E, Qt::ControlModifier);
    check(!bounce_dialog_open() && (starts_of(lead) == std::vector<int>{0, 4}));
    ctx.reached("clip split: bouncing has moved to Ctrl+Shift+R");

    // ------------------------------------ saved and reopened split
    const auto saved_lead = lane(lead);
    const auto before_save = bounce("before-save");
    const QString project_path = ctx.parser.value("project");
    check(!project_path.isEmpty() && c.saveProjectFile(project_path));
    check(c.loadProjectFile(project_path));
    c.flushRecompile();
    layout();
    const auto reopened = lane(lead);
    check(reopened.size() == 2 && reopened.size() == saved_lead.size());
    for (std::size_t index = 0; index < std::min(reopened.size(), saved_lead.size()); ++index)
        check(reopened[index].start == saved_lead[index].start && reopened[index].offset == saved_lead[index].offset &&
              reopened[index].length == saved_lead[index].length);
    check(seam_at(lead, 4) && seam_at(bass, 1));
    const auto after_open = bounce({});
    check(ten_bars(before_save) && after_open == before_save);
    ctx.reached("clip split: a split clip is saved and reopened split");

    // Off the seams, so the picture shows them and not the playhead.
    put_playhead(6);
    check(ctx.save_screenshot());
    ctx.finish(" | lead in " + std::to_string(lane(lead).size()) + " clips, bass in " +
               std::to_string(lane(bass).size()));
}

[[maybe_unused]] const bool registered = register_scenario("clip_split", run_clip_split);

} // namespace
} // namespace blokkily::verify
