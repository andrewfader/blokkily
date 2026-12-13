#pragma once

#include "blokkily/model/arpeggiator.hpp"
#include "blokkily/model/midi_learn.hpp"

#include "blokkily/model/loop.hpp"
#include "blokkily/model/metronome.hpp"
#include "blokkily/model/modulation.hpp"
#include "blokkily/model/pattern.hpp"
#include "blokkily/model/processor_address.hpp"
#include "blokkily/model/scale.hpp"
#include "blokkily/model/scene_launcher.hpp"
#include "blokkily/model/state_blob.hpp"
#include "blokkily/model/timebase.hpp"
#include "blokkily/model/tuning.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace blokkily {

// One instrument the project expects to reconstruct on load. The state blob is
// whatever the adapter's save_state() produced, kept opaque here so that
// format-specific details stay behind the plugin adapters.
struct InstrumentSlot {
    std::string format;     // "CLAP", "VST3", or "SoundFont"
    std::string path;       // module, bundle, or SF2/SF3 file
    std::string identifier; // CLAP plugin id or VST3 identifier; may be empty
    StateBlob state; // shared by the song's copies (undo, versions)

    friend bool operator==(const InstrumentSlot&, const InstrumentSlot&) = default;
};

// An effect is loaded exactly like an instrument, so it is described the same
// way (plan §F-E).
using PluginSlot = InstrumentSlot;

// A channel strip. Gain is in decibels because that is the unit a mixer is
// operated in; the engine converts once, at the boundary.
struct MixerStrip {
    double gain_db = 0.0;
    double pan = 0.0; // -1 hard left, 0 centre, +1 hard right
    bool mute = false;
    bool solo = false;

    friend bool operator==(const MixerStrip&, const MixerStrip&) = default;
};

// --- Effects ---------------------------------------------------------------

// One saved parameter value of an effect, in the plugin's own units. Plugins
// that keep their settings in their state blob leave the list empty; built-in
// effects, which have no blob, store their settings here.
struct EffectParameter {
    std::int32_t id = 0;
    double value = 0.0;

    friend bool operator==(const EffectParameter&, const EffectParameter&) = default;
};

// One insert on a track, a return bus, or the master bus. Inserts run in
// vector order. A bypassed slot keeps its plugin loaded but passes audio
// through untouched. `sidechain` names the track whose signal keys the effect
// (wave 5.2): that track's audio after its own inserts and before its fader,
// so muting or pulling down the key track never stops the ducking. A track's
// insert cannot key from its own track, and keys may not form a loop.
struct EffectSlot {
    PluginSlot plugin;
    bool bypass = false;
    std::vector<EffectParameter> parameters; // ids unique within the slot
    std::optional<std::uint32_t> sidechain{};

    friend bool operator==(const EffectSlot&, const EffectSlot&) = default;
};

// A track's send to a return bus (`bus` indexes Song::returns). Post-fader
// sends are taken after the strip gain and before pan (decision 10); pre-fader
// sends are taken after the insert chain and before the strip gain. A track
// sends to each return at most once.
struct Send {
    std::size_t bus = 0;
    double level_db = 0.0;
    bool pre_fader = false;

    friend bool operator==(const Send&, const Send&) = default;
};

// A return bus: effects fed by the tracks' sends, mixed into the master bus.
// Returns are solo-safe (decision 10): soloing a track never silences them.
struct ReturnBus {
    std::string name = "Return";
    std::vector<EffectSlot> inserts;
    MixerStrip mix;

    friend bool operator==(const ReturnBus&, const ReturnBus&) = default;
};

// --- Recording input --------------------------------------------------------

// What a track records and monitors. One R button (`armed`) arms notes and
// audio together (decision 3). Arm and input state are saved with the project
// but are not part of undo (decision 5).
struct TrackInput {
    enum class Source : std::uint8_t { none, midi, audio, midi_and_audio };
    enum class Monitor : std::uint8_t { off, automatic, on }; // automatic: while armed

    bool armed = false;
    Source source = Source::midi;
    std::int8_t midi_channel = -1;         // -1 = every channel, else 0..15
    std::uint16_t audio_first_channel = 0; // first device input channel, 0-based
    std::uint8_t audio_channels = 2;       // 1 = mono, 2 = stereo pair
    Monitor monitor = Monitor::automatic;

    friend bool operator==(const TrackInput&, const TrackInput&) = default;
};

// --- Automation -------------------------------------------------------------

// What an automation lane drives. `gain` (dB), `pan` (-1..+1) and `mute` (0
// heard, 1 muted; 0.5 and above mutes) drive the strip of the bus `processor`
// names, whose slot must then be -1. `parameter`
// drives one parameter of the processor at `processor`: a track's instrument
// (slot -1) or an insert on any bus. The index and id say which parameter, the
// same way a ParameterLock does. Parameter values are in the plugin's units.
struct AutomationTarget {
    enum class Kind : std::uint8_t { parameter, gain, pan, mute };

    Kind kind = Kind::parameter;
    std::int32_t parameter_index = 0;
    std::string parameter_id;
    ProcessorAddress processor{};

    friend bool operator==(const AutomationTarget&, const AutomationTarget&) = default;
};

struct AutomationPoint {
    Tick at = 0;
    double value = 0.0;

    friend bool operator==(const AutomationPoint&, const AutomationPoint&) = default;
};

// How a track's lanes behave while the transport plays (decision 3). Read
// plays the lanes back; touch writes while a control is held and returns to
// the lane on release; latch keeps writing the last value until the transport
// stops; write overwrites everything the playhead crosses; off ignores the
// lanes and leaves the static mixer and parameter values in charge.
enum class AutomationMode : std::uint8_t { off, read, touch, latch, write };

// A breakpoint envelope. Points are sorted by tick and ramp linearly between
// neighbours. Two points may share a tick, which makes a jump: the first is
// the value arriving at the tick, the second the value leaving it. No tick
// holds more than two points. Before the first point the lane holds the first
// value; after the last it holds the last value.
struct AutomationLane {
    AutomationTarget target;
    std::vector<AutomationPoint> points;

    // The lane's value at `at` (the leaving value at a jump), or nothing when
    // the lane has no points.
    [[nodiscard]] std::optional<double> value_at(Tick at) const;
    // Replaces the envelope over [from, to] with a recorded pass (points
    // sorted by tick, all inside [from, to]) and keeps everything outside
    // unchanged: the old envelope runs up to `from` and resumes after `to`,
    // with a jump wherever the pass does not meet it. An empty pass, a pass
    // with a point outside the range or out of order, or to < from changes
    // nothing and returns false.
    bool write_pass(Tick from, Tick to, std::span<const AutomationPoint> pass);
    // Removes points the envelope does not need. A point goes when the ramp
    // between the points kept on either side passes within `tolerance` of it
    // and of every other point dropped between them. Jumps and the two end
    // points always stay.
    void thin(double tolerance);
    // Sorted, at most two points per tick, every value finite.
    [[nodiscard]] bool well_formed() const;

    friend bool operator==(const AutomationLane&, const AutomationLane&) = default;
};

// An auxiliary output of the instrument on another track (wave 5.2):
// output `output` of track `track`'s instrument, where 1 is the first output
// after the main one (a CLAP output port that is not the main one, a VST3 aux
// output bus).
struct InstrumentOutput {
    std::uint32_t track = 0;
    std::uint32_t output = 1;

    static constexpr std::uint32_t maximum_output = 32;
    friend bool operator==(const InstrumentOutput&, const InstrumentOutput&) = default;
};

struct Track {
    std::string name = "Track";
    InstrumentSlot instrument;
    MixerStrip mix;
    std::vector<EffectSlot> inserts;
    std::vector<Send> sends;
    TrackInput input;
    std::vector<AutomationLane> automation;
    AutomationMode automation_mode = AutomationMode::read;
    // A multi-output instrument's channel: when set, the track's signal is
    // that output of another track's instrument, rendered after it, instead
    // of an instrument of its own (it has none). Everything after the
    // instrument stage - clips, input, inserts, fader, pan, mute, solo,
    // sends, automation - works on it as on any track. The output reaches
    // the mix through this track alone: it is never also mixed into the
    // source track. Each output feeds at most one track.
    std::optional<InstrumentOutput> source{};
    // Notes held on the track arpeggiated before its instrument hears them.
    Arpeggiator arp;
    // Frozen (features/track_freeze.feature): the track plays its freeze
    // clip - its instrument and inserts rendered to audio - and they are
    // not loaded; its fader, pan, sends and mutes still apply.
    bool frozen = false;
    // The colour the track is drawn in, as "#rrggbb"; empty is the
    // window's own colour for its place in the song.
    std::string colour;
};

// One part of a section: the notes one track plays in it. `section` and
// `track` say which. In a song without sections (Song::sections empty) they
// mean nothing and every slot is a pattern of its own, as before sections.
struct PatternSlot {
    std::string name = "Pattern";
    Pattern pattern{1920, 480};
    std::size_t section = 0;
    std::size_t track = 0;
    // The clef the score view writes this part in, by its English name
    // ("Treble", "Bass", "Alto", ...): a piano's two hands read two clefs.
    // Notation only - nothing that sounds depends on it.
    std::string clef = "Treble";
};

// A section of the song: what a producer calls a pattern (VERSE, CHORUS).
// It holds one part (a PatternSlot) for every track, all the same length, so
// selecting a track edits that track's part of the open section and adding a
// track gives it an empty part in every section. A clip still places one
// part on one track's timeline, so each track's lane can leave a section out
// or play another section's part in a bar.
struct Section {
    std::string name = "Pattern";
    // How the score view writes the section: its key in fifths (-7 to 7),
    // and its meter, which follows the song's meter while `meter_beats` is
    // 0. Unmetered writes it as chant, with no barlines. Notation only.
    int key_fifths = 0;
    int meter_beats = 0;
    int meter_unit = 4;
    bool unmetered = false;
    // One pass of a looped MIDI recording (features/comping_and_punch.feature):
    // the section exists to hold a take, is placed by the take's clip, and is
    // not offered among the song's patterns.
    bool take = false;

    friend bool operator==(const Section&, const Section&) = default;
};

// One placement of a pattern on one track's timeline. `repeats` is how many
// times the pattern runs back to back from `start`; each repetition counts as
// the next loop, so probability and loop conditions keep working in a song.
// `length`, when not 0, cuts the clip that many ticks after its start (a take
// the scene launcher printed that stopped part-way through a loop): nothing
// starts from the cut on, and a note still sounding there is released there.
// It is never longer than the repeats it cuts.
// `offset`, when not 0, trims the clip's front: it sounds from that many
// ticks into its repeats (which may be past the first), so the tail of a clip
// split around a printed take plays exactly what it played before, loop
// numbers included. What starts before the trim is not played. `length`
// counts from `start`, after the trim.
struct Clip {
    std::size_t track = 0;
    std::size_t pattern = 0;
    Tick start = 0;
    std::uint32_t repeats = 1;
    Tick length = 0;
    Tick offset = 0;
    // A take kept but not played (features/comping_and_punch.feature), as an
    // audio clip can be.
    bool comped_out = false;

    // The ticks the clip covers, given its pattern's length.
    [[nodiscard]] Tick span(Tick pattern_length) const noexcept {
        const Tick repeated = pattern_length * static_cast<Tick>(repeats < 1 ? 1 : repeats);
        const Tick whole = repeated > offset ? repeated - offset : 0;
        return length > 0 && length < whole ? length : whole;
    }
    // Where in the pattern tick `at` of the song falls, for a tick the clip
    // covers.
    [[nodiscard]] Tick pattern_tick(Tick at, Tick pattern_length) const noexcept {
        return pattern_length <= 0 ? 0 : (at - start + offset) % pattern_length;
    }
};

// --- Audio ------------------------------------------------------------------

// An audio file the song plays from, with what it looked like when it was
// imported or recorded, so a file that has since changed is reported missing
// rather than played wrong.
struct AudioFileRef {
    std::filesystem::path path; // absolute in memory; stored project-relative
    std::uint64_t frames = 0;
    std::uint32_t sample_rate = 0;
    std::uint16_t channels = 0;

    friend bool operator==(const AudioFileRef&, const AudioFileRef&) = default;
};

using AudioClipId = std::uint64_t;

// How an audio clip is stretched and pitched (item 3.6, decision 7). The
// default changes nothing: the clip plays its file's frames at the file's
// speed and pitch.
//
// With `follow_tempo` on and a `source_bpm` known, the clip follows the
// song's tempo map: a beat of the recording (60 / source_bpm seconds of it,
// counted from the clip's first frame) lasts `ratio` beats of the song,
// across tempo steps and ramps, without its pitch changing. Otherwise
// `ratio` is a plain stretch: the clip lasts `ratio` times as long as its
// frames do, whatever the tempo. `semitones` and `cents` shift the pitch
// without changing the length.
//
// A warped clip does not play its file directly: it plays a rendition of it
// rendered off the audio thread (clip_warp.hpp).
struct ClipWarp {
    bool follow_tempo = false;
    double source_bpm = 0.0;   // 0: not known yet
    double ratio = 1.0;
    std::int32_t semitones = 0;
    double cents = 0.0;

    static constexpr double minimum_ratio = 0.25;
    static constexpr double maximum_ratio = 4.0;
    static constexpr std::int32_t maximum_semitones = 24;
    static constexpr double maximum_cents = 100.0;
    static constexpr double minimum_source_bpm = 20.0;
    static constexpr double maximum_source_bpm = 400.0;

    // Following the tempo map: switched on and with a tempo to follow from.
    [[nodiscard]] bool follows() const noexcept { return follow_tempo && source_bpm > 0.0; }
    // True when the clip plays a rendition rather than its file.
    [[nodiscard]] bool active() const noexcept {
        return follows() || ratio != 1.0 || semitones != 0 || cents != 0.0;
    }
    // The frequency factor of the pitch shift: 2 for +12 semitones.
    [[nodiscard]] double pitch_scale() const noexcept;
    // Every value finite and inside its range.
    [[nodiscard]] bool valid() const noexcept;

    friend bool operator==(const ClipWarp&, const ClipWarp&) = default;
};

// One placement of a stretch of an audio file on a track. `id` is a stable
// identity (never 0, unique in the song) so a drag keeps hold of its clip
// while other clips are added or removed. Frames count at the file's own
// sample rate. Clips on one track may overlap, and overlapping clips sum
// (decision 6).
struct AudioClip {
    AudioClipId id = 0;
    std::size_t track = 0;
    std::size_t file = 0; // indexes Song::audio_files
    Tick start = 0;
    std::uint64_t offset_frames = 0; // first frame of the file that plays
    std::uint64_t length_frames = 0;
    double gain_db = 0.0;
    std::uint64_t fade_in_frames = 0;
    std::uint64_t fade_out_frames = 0;
    // Stretch and pitch (item 3.6). The frames above always count the file's
    // own frames at its own rate, warped or not.
    ClipWarp warp;
    // A take kept but not played: another take of the same bars was chosen
    // over it (comping.hpp).
    bool comped_out = false;
    // The render of a frozen track: plays while its track is frozen, and
    // the track's other clips (already in it) do not.
    bool freeze = false;

    friend bool operator==(const AudioClip&, const AudioClip&) = default;
};

// Where an audio clip's audio sounds in the song, warp included. `seconds`
// counts the clip's own audio at its file's speed from its first played frame
// (offset_frames). The tick is fractional. Seconds beyond the clip are
// extrapolated with the same rule, so trimming can ask where a hidden frame
// would sound.
[[nodiscard]] double audio_clip_tick_at(const Song& song, const AudioClip& clip, double seconds);
// The inverse: how many seconds of the clip's audio have sounded by `tick`
// (negative before the clip's start).
[[nodiscard]] double audio_clip_seconds_at(const Song& song, const AudioClip& clip, double tick);

// The arrangement: named patterns, tracks that play them, and the clips that
// say when. A song with one track, one pattern, and one clip is the pattern
// sequencer this grew out of, so nothing has to opt in to the timeline.
struct Song {
    std::vector<PatternSlot> patterns{PatternSlot{}};
    std::vector<Track> tracks{Track{}};
    std::vector<Clip> clips{Clip{}};
    // The sections the patterns are parts of (Section). Empty in a song built
    // without them; adopt_sections() gives such a song its sections.
    std::vector<Section> sections;
    // The producer's notes on the song: free text, saved with it.
    std::string notes;
    double master_gain_db = 0.0;
    // The tuning and scale the song is written in. Editors, keyboards, and the
    // engine all read these, so nothing can be in a different key from the
    // notes it is editing.
    Tuning tuning{};
    Scale scale{};
    int root_degree = 60;
    // With auto-scale on, a note written anywhere lands on the nearest degree
    // of the scale rather than between its notes.
    bool auto_scale = false;
    std::vector<AudioFileRef> audio_files;
    std::vector<AudioClip> audio_clips;
    std::vector<ReturnBus> returns;
    std::vector<EffectSlot> master_inserts;
    // Added to the measured device round trip when a recording is placed
    // (plan C21): the correction for a device that misreports its latency.
    std::int64_t record_offset_samples = 0;
    // When each tick sounds, and how ticks group into bars (plan F-A). The
    // only tempo the song has: the engine, the transport and recording all
    // read these.
    TempoMap tempo;
    MeterMap meter;
    // The click and the count-in (item 3.7): session settings saved with the
    // song, kept as they are by undo.
    MetronomeSettings metronome;
    // Playback wrap in the arrangement: while enabled, the engine wraps at
    // `loop.end` back to `loop.start`. An export still renders the whole
    // song. Saved with the project, never a step of history.
    ArrangementLoop loop;
    // The non-linear clip / scene launcher matrix (Item 5).
    SceneMatrix launcher;
    // LFOs, macros and envelope followers, and the parameters each moves
    // (modulation.hpp). At most maximum_modulators.
    std::vector<Modulator> modulators;
    // Hardware controllers bound to mixer controls and macros (midi_learn.hpp),
    // at most one binding per channel and controller.
    std::vector<MidiBinding> midi_bindings;

    [[nodiscard]] Pattern& pattern(std::size_t index = 0) { return patterns.at(index).pattern; }
    [[nodiscard]] const Pattern& pattern(std::size_t index = 0) const {
        return patterns.at(index).pattern;
    }
    // Ticks from the start of the song to the end of its last clip. An audio
    // clip ends where its last frame falls under the tempo map, found in
    // seconds so the song's length needs no sample rate. A song whose clips
    // are all empty still lasts one pattern, so transport has somewhere to run.
    [[nodiscard]] Tick length() const;
    // The resolution the song's ticks are counted at: the first pattern's.
    [[nodiscard]] Tick ticks_per_beat() const;
    [[nodiscard]] bool any_solo() const;
    // Whether track `index` is soloed as the mix hears it: its own solo, or
    // for a multi-output instrument's channel (Track::source) its source
    // track's solo too, because an aux output is that instrument's sound.
    // Soloing a channel alone does not solo its source.
    [[nodiscard]] bool soloed(std::size_t index) const;
    // Track `index`'s strip as the mix applies it: its own, with `solo` read
    // through soloed().
    [[nodiscard]] MixerStrip heard_strip(std::size_t index) const;
    // True when every cross-reference resolves and every value is in range:
    // clips name existing tracks and patterns; audio clips have unique non-zero
    // ids, name an existing track and file, stay inside the file and fit their
    // fades; sends name existing returns, once each; effect slots name a
    // plugin format; inputs and automation lanes are well formed and every
    // lane's target names a processor that exists; every insert's sidechain
    // names another track and the keys form no loop; every modulator is in
    // range, a follower follows a track that exists, and each modulation
    // target names a processor that exists, once per modulator. Overlapping
    // audio clips are allowed. A track fed by an instrument output has no
    // instrument of its own and names another track and an output from 1;
    // each output feeds one track, and keys and outputs together form no
    // loop. When it returns false and `why` is given, `why` says which rule
    // failed.
    [[nodiscard]] bool consistent(std::string* why = nullptr) const;
    // Removes track `index` with everything that belongs to it (its clips, its
    // audio clips, and automation lanes elsewhere that target its strip or its
    // processors) and re-indexes what remains. A track fed by the removed
    // track's instrument keeps its strip and loses its source. Returns the old-to-new index of
    // every track (nothing for the removed one), or an empty vector, changing
    // nothing, when `index` does not exist or is the only track.
    std::vector<std::optional<std::size_t>> remove_track(std::size_t index);
    // Moves track `from` to position `to`, the tracks between shifting over,
    // and re-indexes everything that names a track (clips, parts, audio
    // clips, launcher cells, lanes, keys, channels, modulators, controller
    // bindings). Returns the old-to-new index of every track, or an empty
    // vector, changing nothing, when either index does not exist or they are
    // the same.
    std::vector<std::optional<std::size_t>> move_track(std::size_t from, std::size_t to);
    // Removes insert `slot` of the bus `kind`/`bus` names, with the automation
    // lanes and modulation targets that drive it; lanes and targets on the
    // inserts after it follow them to their new slots. False, changing
    // nothing, when there is no such insert.
    bool remove_insert(BusKind kind, std::size_t bus, std::size_t slot);
    // Removes return `bus`: the sends into it, and the automation lanes and
    // modulation targets on its inserts; later returns move down one.
    bool remove_return(std::size_t bus);
    // Drops audio files no audio clip plays and re-indexes the clips. Returns
    // the old-to-new index of every file. Run on save only, so that undo can
    // bring back a clip whose file is still listed.
    std::vector<std::optional<std::size_t>> prune_audio_files();
    // Prints a take the scene launcher played (wave 6.1) into the arrangement:
    // pattern `pattern` on track `track` from `start` to `end`, as clips of
    // at most `cycle` repeats each (the loops a launched pattern repeats in;
    // a cycle of 1 is one clip), the last one cut at `end`. A clip of that track the take covers makes
    // room: it is split around the take. What it played before the take stays
    // (cut where the take begins), and what it played after the take's end
    // stays too, as a clip trimmed (Clip::offset) to go on exactly where it
    // would have been; only the stretch the take covers goes.
    // False, changing nothing, when the track or the pattern does not exist
    // or the take is empty.
    // Keeps every clip of pattern `pattern` inside its repeats after the
    // pattern's length changed: a trim past them keeps its place in the loop,
    // a cut past them is dropped.
    void fit_clips(std::size_t pattern);
    bool print_take(std::size_t track, std::size_t pattern, Tick start, Tick end,
                    std::uint32_t cycle = 1);
    // --- Sections (song_sections.cpp) --------------------------------------
    // The part track `track` plays in section `section`, or nothing.
    [[nodiscard]] std::optional<std::size_t> part(std::size_t section, std::size_t track) const;
    // Gives a song without sections its sections, keeping what it plays: each
    // pattern becomes a section, the part of the first track that plays it
    // (track 0 when none does); every other track that plays it gets a copy
    // of its own, with its clips and launcher cells moved onto that copy; and
    // every other track gets an empty part, placed wherever its section is
    // and the track is free. Sections that do not fit the patterns and tracks
    // (sections_whole() is false: a song edited as a list of patterns) are
    // rebuilt the same way. A song whose sections fit, or with no tracks, is
    // left alone.
    void adopt_sections();
    // Whether the song has sections and they fit its patterns and tracks:
    // exactly one part per section and track, all of a section's parts the
    // same length.
    [[nodiscard]] bool sections_whole() const;
    // Adds a section of `length` ticks at `ticks_per_beat`, with an empty part
    // for every track. Returns its index.
    std::size_t add_section(std::string name, Tick length, Tick ticks_per_beat);
    // Track `track` was appended: gives it an empty part in every section.
    void add_track_parts(std::size_t track);
    // Removes section `section` with its parts, their clips and launcher
    // cells; later patterns and sections move down. False, changing nothing,
    // when it does not exist or is the only one.
    bool remove_section(std::size_t section);
    // Removes pattern `index` with its clips and launcher cells; later
    // patterns move down. Does not touch sections.
    void remove_pattern(std::size_t index);
    // Places section `section` from `start` on every track whose timeline is
    // free there, as one clip of its part each. Returns how many it placed.
    std::size_t place_section(std::size_t section, Tick start);

    // An id no audio clip in the song uses yet.
    [[nodiscard]] AudioClipId next_audio_clip_id() const;
    // Compiles one track's whole timeline into song-absolute ticks, expanding
    // every clip repetition. Returns nothing the track cannot play.
    [[nodiscard]] ScheduledEvents arrange(std::size_t track, std::uint64_t seed = 0) const;
};

// --- Splitting and joining clips (song_sections.cpp) ---------------------------
// features/clip_split_and_join.feature. A split plays exactly what the clip
// played, and a join is its exact inverse, so arranging by cutting changes
// nothing that is heard until a piece is moved or removed.

// The most repeats one clip holds, by hand or by a join.
inline constexpr std::uint32_t max_clip_repeats = 64;

// Whether `tail` goes on exactly where `head` stops: the same track and
// pattern, end to end on the song's timeline, and in the pattern too, so the
// notes after the seam are the ones the head would have played next. The two
// pieces of a split do, and so does a pattern placed again where its last
// placement ended. Song::arrange plays such a pair as it would one clip.
[[nodiscard]] bool clip_continues(const Clip& head, const Clip& tail, Tick pattern_length);

// Cuts clip `clip` in two at tick `at`. The head keeps its place and stops
// at `at`: as whole repeats when the cut falls on the end of one, cut short
// (Clip::length) otherwise. The tail is a copy from `at` on, trimmed
// (Clip::offset) to go on where the clip had got to, its repeats still
// counted from the clip's start so its loops number as they did. Returns the
// tail's index (it is appended), or nothing, changing nothing, when `at` is
// not strictly inside the clip.
std::optional<std::size_t> split_clip(Song& song, std::size_t clip, Tick at);

// Whether clip `tail` joins onto clip `head`. Only pieces that continue each
// other join: one track and one pattern, the tail starting where the head
// ends and going on from where the head stopped in the pattern (so a run of
// whole repeats laid end to end joins too), neither comped out nor a take,
// whose stacks keep their own comping, and no more than max_clip_repeats
// between them.
[[nodiscard]] bool can_join_clips(const Song& song, std::size_t head, std::size_t tail);

// Joins clip `tail` onto clip `head` when can_join_clips allows it, the tail
// erased and the head lengthened over it. A join that ends on a whole repeat
// reads as whole repeats again (length 0). False, changing nothing,
// otherwise.
bool join_clips(Song& song, std::size_t head, std::size_t tail);

// Whether clip `clip` places a MIDI take: a take section's part
// (Section::take), which comping (blokkily/audio/comping.hpp) stacks.
[[nodiscard]] bool is_midi_take(const Song& song, std::size_t clip);

} // namespace blokkily
