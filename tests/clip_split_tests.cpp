// Splitting and joining clips (features/clip_split_and_join.feature), proved
// on the song itself: a split plays exactly what the clip played, a join is
// the exact inverse of a split, only pieces that continue each other join,
// and a split clip survives the project file.
//
// Run with a case name; each case is its own CTest test (clip_split_<case>).

#include "blokkily/model/song.hpp"
#include "blokkily/project/project.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

using namespace blokkily;

namespace {

constexpr Tick bar = 1920;

void require(bool value, const std::string& message) {
    if (!value) throw std::runtime_error(message);
}

void note(Pattern& pattern, Tick start, int key) {
    Trigger trigger;
    trigger.start = start;
    trigger.duration = 120;
    trigger.musical_data = Note{static_cast<std::int16_t>(key), 0.8F, 0.0F};
    (void)pattern.add(trigger);
}

// What a track plays, as (start, duration, key) in time order.
std::vector<std::tuple<Tick, Tick, int>> heard(const Song& song, std::size_t track = 0) {
    std::vector<std::tuple<Tick, Tick, int>> notes;
    for (const auto& scheduled : song.arrange(track).notes)
        notes.emplace_back(scheduled.start, scheduled.duration, scheduled.key);
    std::sort(notes.begin(), notes.end());
    return notes;
}

bool same_clip(const Clip& a, const Clip& b) {
    return a.track == b.track && a.pattern == b.pattern && a.start == b.start && a.repeats == b.repeats &&
           a.length == b.length && a.offset == b.offset && a.comped_out == b.comped_out;
}

// RIFF, one bar with a note on each beat (keys 60 to 63), and FILL, another
// one-bar pattern, on one track. Every clip is laid down by the case.
Song riff_song() {
    Song song;
    Pattern riff(bar, 480);
    for (int beat = 0; beat < 4; ++beat) note(riff, beat * 480, 60 + beat);
    Pattern fill(bar, 480);
    note(fill, 0, 72);
    song.patterns = {{"RIFF", std::move(riff)}, {"FILL", std::move(fill)}};
    song.tracks = {Track{}, Track{}};
    return song;
}

constexpr std::size_t riff = 0;
constexpr std::size_t fill = 1;

void round_trip() {
    // A clip of 8 whole repeats, split in its fifth bar and mid-bar.
    for (const Tick at : {4 * bar, 4 * bar + 960, Tick{1}, 8 * bar - 1}) {
        auto song = riff_song();
        song.clips = {{0, riff, 0, 8}};
        const auto original = song.clips.front();
        const auto before = heard(song);
        const auto tail = split_clip(song, 0, at);
        require(tail.has_value() && song.clips.size() == 2, "a split inside the clip makes two clips");
        const auto& head = song.clips[0];
        const auto& piece = song.clips[*tail];
        require(head.start == 0 && head.span(bar) == at, "the head runs to the cut");
        require(piece.start == at && piece.offset == at && piece.span(bar) == 8 * bar - at &&
                    piece.pattern == riff,
                "the tail starts at the cut, trimmed to where the clip had got to");
        require(heard(song) == before, "a split plays the same notes");
        require(join_clips(song, 0, *tail), "the pieces join");
        require(song.clips.size() == 1 && same_clip(song.clips.front(), original),
                "and joined they are exactly the clip that was split");
    }

    // A clip already trimmed at its front (the tail of an earlier split),
    // split again and joined: still exactly itself.
    auto song = riff_song();
    song.clips = {{0, riff, 3 * bar, 8, 0, 3 * bar}};
    const auto trimmed = song.clips.front();
    const auto before = heard(song);
    const auto tail = split_clip(song, 0, 5 * bar);
    require(tail && song.clips[*tail].offset == 5 * bar && song.clips[*tail].span(bar) == 3 * bar,
            "a trimmed clip's tail is trimmed further");
    require(heard(song) == before, "and plays what it played");
    require(join_clips(song, 0, *tail) && same_clip(song.clips.front(), trimmed),
            "joined, it is the trimmed clip again");

    // Nothing is cut at or outside a clip's ends.
    for (const Tick outside : {3 * bar, 8 * bar, Tick{0}, 9 * bar})
        require(!split_clip(song, 0, outside) && song.clips.size() == 1, "a split at or past an end is refused");
    require(!split_clip(song, 7, 4 * bar), "a clip that does not exist is not split");
}

// A split changes nothing that is heard, whatever the notes are doing at the
// seam: the two pieces go on as the one clip did.
void seams() {
    Song song;
    Pattern phrase(bar, 480);
    // Nudged ahead of the bar: it sounds just before each repeat begins.
    Trigger early;
    early.start = 0;
    early.micro_offset = -10;
    early.musical_data = Note{60, 0.8F, 0.0F};
    (void)phrase.add(early);
    // Every other loop only, so a piece that lost count would be heard.
    Trigger alternate;
    alternate.start = 960;
    alternate.play_on_loop = 2;
    alternate.musical_data = Note{64, 0.8F, 0.0F};
    (void)phrase.add(alternate);
    // Held over the bar line into the next repeat.
    Trigger held;
    held.start = 3 * 480 + 240;
    held.duration = 480;
    held.musical_data = Note{67, 0.8F, 0.0F};
    (void)phrase.add(held);
    song.patterns = {{"PHRASE", std::move(phrase)}};
    song.tracks = {Track{}};
    // The clip to split follows a placement of the same pattern, so its
    // loops number on from that one, and another follows it.
    const std::vector<Clip> laid_out = {{0, 0, bar, 2}, {0, 0, 3 * bar, 4}, {0, 0, 7 * bar, 1}};
    song.clips = laid_out;
    const auto before = heard(song);
    require(before.size() > 14, "the phrase is heard in every bar");

    for (const Tick at : {5 * bar, 4 * bar, 6 * bar, 4 * bar + 960, 3 * bar + 1, 7 * bar - 1}) {
        song.clips = laid_out;
        const auto tail = split_clip(song, 1, at);
        require(tail.has_value(), "the clip splits");
        require(heard(song) == before, "a split at tick " + std::to_string(at) + " plays the same notes");
        // Split again, further on: three pieces still play as one.
        if (at + bar < 7 * bar) {
            require(split_clip(song, *tail, at + bar).has_value(), "the tail splits again");
            require(heard(song) == before, "and three pieces play the same notes");
        }
    }

    // On a bar line both pieces are whole repeats, with nothing cut.
    song.clips = laid_out;
    const auto tail = split_clip(song, 1, 5 * bar);
    require(tail && same_clip(song.clips[1], {0, 0, 3 * bar, 2}) &&
                same_clip(song.clips[*tail], {0, 0, 5 * bar, 4, 0, 2 * bar}),
            "a split on a bar line leaves whole repeats either side");

    // A piece moved away from its other half is a clip of its own again: it
    // lets go of the note held at its cut.
    song.clips = {{0, 0, 0, 2}};
    const Tick held_cut = 3 * 480 + 360; // 120 ticks into the held note
    require(split_clip(song, 0, held_cut).has_value(), "the clip splits inside the held note");
    song.clips[1].start += 4 * bar;
    const auto apart = heard(song);
    require(std::any_of(apart.begin(), apart.end(), [](const auto& note) {
                return std::get<2>(note) == 67 && std::get<0>(note) + std::get<1>(note) == held_cut;
            }),
            "apart from its tail, the head stops the held note at its cut");
}

void join_rules() {
    const auto refused = [](Song song, const std::string& why) {
        const auto clips = song.clips;
        require(!join_clips(song, 0, 1), why);
        require(song.clips.size() == clips.size(), why + ", changing nothing");
    };
    auto song = riff_song();
    song.clips = {{0, riff, 0, 1}, {0, fill, bar, 1}};
    refused(song, "different patterns do not join");
    song.clips = {{0, riff, 0, 1}, {1, riff, bar, 1}};
    refused(song, "clips on different tracks do not join");
    song.clips = {{0, riff, 0, 1}, {0, riff, 2 * bar, 1}};
    refused(song, "clips with a gap between them do not join");
    // End to end, but the second does not go on from where the first stops
    // in the pattern: half a bar, then a whole bar from its start.
    song.clips = {{0, riff, 0, 1, 960}, {0, riff, 960, 1}};
    refused(song, "a clip that does not continue the pattern does not join");
    song.clips = {{0, riff, 0, 1}, {0, riff, bar, 1}};
    song.clips[1].comped_out = true;
    refused(song, "a clip comped out does not join");
    song.clips = {{0, riff, 0, 40}, {0, riff, 40 * bar, 30}};
    refused(song, "a join past 64 repeats is refused");
    {
        // Takes keep their own comping.
        auto takes = riff_song();
        const auto section = takes.add_section("TAKE 1", bar, 480);
        takes.sections[section].take = true;
        const auto part = *takes.part(section, 0);
        takes.clips = {{0, part, 0, 1}, {0, part, bar, 1}};
        refused(takes, "takes do not join");
    }

    // A run laid out by Ctrl+D, whole repeats end to end, joins into whole
    // repeats; so does a run that ends on a cut, which keeps its cut.
    song.clips = {{0, riff, 0, 1}, {0, riff, bar, 1}};
    const auto before = heard(song);
    require(join_clips(song, 0, 1) && song.clips.size() == 1, "a run joins");
    require(same_clip(song.clips.front(), {0, riff, 0, 2}), "into one clip of two whole repeats");
    require(heard(song) == before, "playing the same notes");
    song.clips = {{0, riff, 0, 2}, {0, riff, 2 * bar, 1, 960}};
    require(join_clips(song, 0, 1) && same_clip(song.clips.front(), {0, riff, 0, 3, 2 * bar + 960}),
            "a run ending on a cut joins and keeps the cut");
    song.clips = {{0, riff, 0, 30}, {0, riff, 30 * bar, 34}};
    require(join_clips(song, 0, 1) && song.clips.front().repeats == 64, "64 repeats is still a clip");
    // The pieces may come in either order in the song.
    song.clips = {{0, riff, bar, 1}, {0, fill, 5 * bar, 1}, {0, riff, 0, 1}};
    require(join_clips(song, 2, 0) && song.clips.size() == 2 && same_clip(song.clips.back(), {0, riff, 0, 2}),
            "the head may come after the tail in the song's order");
}

void project_round_trip() {
    Project project;
    project.song = riff_song();
    project.song.clips = {{0, riff, 0, 4}};
    const auto tail = split_clip(project.song, 0, bar + 960);
    require(tail.has_value(), "the clip splits mid-pattern");
    const auto text = ProjectFile::serialize(project, {});
    std::string error;
    const auto loaded = ProjectFile::parse(text, &error, {});
    require(loaded.has_value(), "the project loads: " + error);
    require(loaded->song.clips.size() == 2 && same_clip(loaded->song.clips[0], project.song.clips[0]) &&
                same_clip(loaded->song.clips[1], project.song.clips[1]),
            "both pieces come back with their offset and length");
    require(heard(loaded->song) == heard(project.song), "and play what they played");
}

} // namespace

int main(int argc, char** argv) {
    const std::string which = argc > 1 ? argv[1] : "";
    try {
        if (which == "round_trip") round_trip();
        else if (which == "join_rules") join_rules();
        else if (which == "project") project_round_trip();
        else if (which == "seams") seams();
        else {
            std::cerr << "unknown case: " << which << '\n';
            return 2;
        }
    } catch (const std::exception& failure) {
        std::cerr << "FAILED: " << failure.what() << '\n';
        return 1;
    }
    return 0;
}
