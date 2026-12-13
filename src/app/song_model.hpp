#pragma once

#include "blokkily/audio/scene_launcher_engine.hpp"
#include "blokkily/model/song.hpp"
#include "blokkily/project/project.hpp"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <vector>

// The session, as the interface sees it: named patterns, mixer tracks, and the
// clips that arrange one over the other. Every editor and the audio engine read
// this one object, so the arrangement, the mixer, and what is heard cannot
// drift apart.
class SongModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList tracks READ tracks NOTIFY songChanged)
    // The tracks' names alone, for lists that show nothing else of a track:
    // unlike `tracks`, a fader move leaves it as it was.
    Q_PROPERTY(QStringList trackNames READ trackNames NOTIFY arrangementChanged)
    Q_PROPERTY(QVariantList patterns READ patterns NOTIFY arrangementChanged)
    Q_PROPERTY(QVariantList clips READ clips NOTIFY arrangementChanged)
    // The timeline as the arrangement draws it: one lane per track, one entry
    // per bar. A property rather than a lookup call, so the view re-reads it
    // whenever the song changes.
    Q_PROPERTY(QVariantList lanes READ lanes NOTIFY arrangementChanged)
    Q_PROPERTY(int trackCount READ trackCount NOTIFY arrangementChanged)
    // The part being edited: the open section's part for the selected track.
    Q_PROPERTY(int currentPattern READ currentPattern NOTIFY arrangementChanged)
    // The sections (what the interface calls patterns) and the open one.
    Q_PROPERTY(QVariantList sections READ sections NOTIFY arrangementChanged)
    Q_PROPERTY(int currentSection READ currentSection NOTIFY arrangementChanged)
    Q_PROPERTY(int patternSwing READ patternSwing NOTIFY arrangementChanged)
    // The open section's tracks swing by different amounts.
    Q_PROPERTY(bool swingVaries READ swingVaries NOTIFY arrangementChanged)
    Q_PROPERTY(int selectedTrack READ selectedTrack NOTIFY arrangementChanged)
    // The clip last clicked on the arrangement, which Delete, Ctrl+D and the
    // Alt arrows act on (features/clip_drag_and_copy.feature): {track,
    // startBar, bars}, or an empty map. Like the selected track it is where
    // the producer is looking, not what the song is: never a step of history
    // and never saved.
    Q_PROPERTY(QVariantMap chosenClip READ chosenClip NOTIFY chosenClipChanged)
    // A clip has been copied and can be pasted.
    Q_PROPERTY(bool clipCopied READ clipCopied NOTIFY clipboardChanged)
    Q_PROPERTY(int bars READ bars NOTIFY arrangementChanged)
    // Every bar the timeline shows, laid out by the meter map (plan F-A): one
    // entry per bar, {start, ticks, numerator, denominator, x0, x1}, where
    // start and ticks are song ticks and x0..x1 is the bar's share of the
    // shown song, from 0 to 1. Clips, the ruler and automation lanes take
    // their geometry from here, so a 7/8 bar is drawn 7/8 as wide as a 4/4 one.
    Q_PROPERTY(QVariantList barLayout READ barLayout NOTIFY arrangementChanged)
    // The tempo lane: every point of the tempo map, {at, bpm, ramp}, in tick
    // order. The first is always at tick 0.
    Q_PROPERTY(QVariantList tempoPoints READ tempoPoints NOTIFY arrangementChanged)
    Q_PROPERTY(double masterGainDb READ masterGainDb NOTIFY mixChanged)
    // Every track's arpeggiator ({enabled, mode, rate, octaves, gate, latch}),
    // and the names its pickers offer (song_model_arpeggiator.cpp).
    Q_PROPERTY(QVariantList arpeggiators READ arpeggiators NOTIFY mixChanged)
    Q_PROPERTY(QStringList arpModes READ arpModes CONSTANT)
    Q_PROPERTY(QStringList arpRates READ arpRates CONSTANT)
    Q_PROPERTY(double masterPeak READ masterPeak NOTIFY metersChanged)
    // The master's meter on the same 60 dB scale as the tracks' meters.
    Q_PROPERTY(double masterMeter READ masterMeter NOTIFY metersChanged)
    // Each track's meter, as the fraction of its bar to light. Kept apart from
    // `tracks` so thirty meter updates a second do not re-read the whole song.
    Q_PROPERTY(QVariantList meters READ meters NOTIFY metersChanged)
    // Edit history. Every change to what the song is — a step, a clip, a
    // track, a fader, the tuning — can be taken back and done again.
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    // What UNDO would take back and REDO would bring again, in the words the
    // HISTORY panel names that step by ("Track renamed TWO"); empty when
    // there is nothing to undo or redo (features/undo_history.feature).
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY stepNamesChanged)
    Q_PROPERTY(QString redoLabel READ redoLabel NOTIFY stepNamesChanged)
    // Whether the song differs from what was last saved or opened. Undoing
    // back to the saved state makes it clean again.
    Q_PROPERTY(bool dirty READ dirty NOTIFY historyChanged)
    // The song's notes: free text, saved with it; each burst of typing is one
    // step of history.
    Q_PROPERTY(QString notes READ notes NOTIFY notesChanged)
    // The versions saved along the way, newest first: {index, name, when,
    // summary}, `index` counting the oldest as 0.
    Q_PROPERTY(QVariantList versions READ versionRows NOTIFY versionsChanged)
    // The song now, in the figures a version row is compared by: {bpm,
    // tracks, patterns, notes}.
    Q_PROPERTY(QVariantMap songFigures READ songFigures NOTIFY arrangementChanged)
    // The tuning and scale the whole session is written in. Every editor, the
    // keyboards, and the engine read these, so nothing on screen can be in a
    // different key from the notes it is editing.
    Q_PROPERTY(QString tuningName READ tuningName NOTIFY tuningChanged)
    Q_PROPERTY(QStringList tuningNames READ tuningNames CONSTANT)
    Q_PROPERTY(int divisions READ divisions NOTIFY tuningChanged)
    Q_PROPERTY(QString scaleName READ scaleName NOTIFY tuningChanged)
    Q_PROPERTY(QStringList scaleNames READ scaleNames CONSTANT)
    Q_PROPERTY(int rootDegree READ rootDegree NOTIFY tuningChanged)
    Q_PROPERTY(QString rootName READ rootName NOTIFY tuningChanged)
    Q_PROPERTY(bool autoScale READ autoScale NOTIFY tuningChanged)
    // Audio clips (item 2.2), as the clip lane draws them: one entry per clip,
    // {id, track, file, name, startTick, endTick, fadeInTick, fadeOutTick,
    // gainDb, lengthSeconds, missing}. The ticks are song ticks through the
    // tempo map; the lane places them with barLayout.
    Q_PROPERTY(QVariantList audioClips READ audioClips NOTIFY audioClipsChanged)
    // How many of the song's audio files could not be found as the song
    // expects them.
    Q_PROPERTY(int missingAudioFiles READ missingAudioFiles NOTIFY audioClipsChanged)
    // How many tracks are armed. With none, what is played goes to the
    // selected track (decision 4).
    Q_PROPERTY(int armedCount READ armedCount NOTIFY arrangementChanged)
    // How many inputs the audio device offers (item 3.2): the choices a
    // strip's input chip steps through. Two when the device has fewer.
    Q_PROPERTY(int audioInputChannels READ audioInputChannels NOTIFY inputChanged)
    Q_PROPERTY(int recordOffset READ recordOffset WRITE setRecordOffset NOTIFY inputChanged)
    // Effects (item 2.4). The rack is the insert chain being edited: the
    // selected track's, a return's, or the master's, as
    // {kind, bus, title, inserts: [{index, name, format, bypass}]}.
    Q_PROPERTY(QVariantMap rack READ rack NOTIFY arrangementChanged)
    Q_PROPERTY(bool masterRacked READ masterRacked NOTIFY arrangementChanged)
    // One row per return bus: {index, letter, name, gainDb, gainText, pan,
    // mute, inserts, racked, peakFraction}.
    Q_PROPERTY(QVariantList returns READ returns NOTIFY songChanged)
    Q_PROPERTY(QVariantList returnMeters READ returnMeters NOTIFY metersChanged)
    // The live values of the sends (per track, one entry per return:
    // {bus, letter, levelDb, levelText, pre, active}) and of the return
    // strips ({gainDb, gainText, pan, mute}). Notified by mixChanged alone, so
    // a send or return fader being dragged is not rebuilt under the pointer
    // by a change to the song's structure.
    Q_PROPERTY(QVariantList sendLevels READ sendLevels NOTIFY mixChanged)
    Q_PROPERTY(QVariantList returnMix READ returnMix NOTIFY mixChanged)
    // Automation (item 3.1; song_model_automation.cpp). The lanes of the
    // selected track, as the lane editor draws them: {index, name, kind,
    // minimum, maximum, points: [{at, value}]}, `at` in song ticks. The
    // lane the editor shows is `selectedLane` (-1 when the track has none).
    Q_PROPERTY(QVariantList automationLanes READ automationLanes NOTIFY arrangementChanged)
    Q_PROPERTY(int selectedLane READ selectedLane NOTIFY arrangementChanged)
    // The modes a track's automation can be in, in the order a click steps
    // through them.
    Q_PROPERTY(QStringList automationModes READ automationModes CONSTANT)
    // The metronome and count-in (item 3.7): the click on or off, its level
    // in dB, and the bars of count-in before a recording (0 to 4). Saved
    // with the song, never a step of history, and left alone by undo.
    Q_PROPERTY(bool metronomeOn READ metronomeOn NOTIFY metronomeChanged)
    Q_PROPERTY(double metronomeLevelDb READ metronomeLevelDb NOTIFY metronomeChanged)
    Q_PROPERTY(int countInBars READ countInBars NOTIFY metronomeChanged)
    // Arrangement loop: on or off, and the bars it spans (end exclusive).
    // Saved with the song, never a step of history, and left alone by undo.
    Q_PROPERTY(bool loopEnabled READ loopEnabled NOTIFY loopChanged)
    // Punch (song_model_comping.cpp): recording keeps only what is played
    // between the loop's IN and OUT, looped or not.
    Q_PROPERTY(bool punch READ punch NOTIFY loopChanged)
    // Looped MIDI passes: each a take (true) or merged (false).
    Q_PROPERTY(bool midiTakes READ midiTakes NOTIFY loopChanged)
    Q_PROPERTY(int loopStartBar READ loopStartBar NOTIFY loopChanged)
    Q_PROPERTY(int loopEndBar READ loopEndBar NOTIFY loopChanged)
    // Modulators (phase 2, wave 5.1; song_model_modulation.cpp). How many the
    // song has - what a panel repeats over, so a dial being dragged is not
    // rebuilt under the pointer - and one row per modulator: {index, kind
    // (lfo|macro|follower), name, shape, rateHz, rateText, value, valueText,
    // sourceTrack, sourceName, targets: [{index, kind, bus, slot, parameter,
    // place, depth, depthText}]}.
    Q_PROPERTY(int modulatorCount READ modulatorCount NOTIFY arrangementChanged)
    Q_PROPERTY(QVariantList modulators READ modulators NOTIFY modulationChanged)
    Q_PROPERTY(QStringList lfoShapes READ lfoShapes CONSTANT)
    // The note values a synced LFO's cycle can last, shortest first ("1/16"
    // ... "4 BARS"; a bar is as long as the meter's bar it falls in).
    Q_PROPERTY(QStringList lfoDivisions READ lfoDivisions CONSTANT)
    // The scene launcher (phase 2, wave 6.1; song_model_launcher.cpp). One
    // row per scene: {index, name, tempo (0: the song's), tempoText, cells:
    // [{track, filled, pattern, name, repeats, quantization, follow}]}, a
    // cell per track of the song. The
    // grid's own quantization (a whole scene's launch, and stops), and the
    // names of the quantizations and follow actions in their menus' order.
    Q_PROPERTY(QVariantList launcherScenes READ launcherScenes NOTIFY arrangementChanged)
    Q_PROPERTY(QString launcherQuantization READ launcherQuantization NOTIFY arrangementChanged)
    Q_PROPERTY(QStringList launchQuantizations READ launchQuantizations CONSTANT)
    Q_PROPERTY(QStringList followActions READ followActions CONSTANT)

public:
    // The arrangement is laid out in bars because that is how a producer reads
    // a timeline; how long each bar is comes from the song's meter map.
    static constexpr int minimum_visible_bars = 8;

    explicit SongModel(QObject* parent = nullptr);

    QVariantList tracks() const;
    QStringList trackNames() const;
    QVariantList patterns() const;
    QVariantList clips() const;
    QVariantList lanes() const;
    int trackCount() const noexcept { return static_cast<int>(song_.tracks.size()); }
    QVariantList sections() const;
    int currentPattern() const;
    int currentSection() const noexcept { return current_section_; }
    // The part track `track` plays in section `section`, or -1.
    Q_INVOKABLE int partOf(int section, int track) const;
    int selectedTrack() const noexcept { return selected_track_; }
    int bars() const;
    QVariantList barLayout() const;
    QVariantList tempoPoints() const;
    // Where bar `bar` starts, and how long it is, in song ticks.
    [[nodiscard]] blokkily::Tick barStart(int bar) const;
    [[nodiscard]] blokkily::Tick barTicks(int bar) const;
    // The bar a tick of the song lies in.
    [[nodiscard]] int barAt(blokkily::Tick tick) const;
    double masterGainDb() const noexcept { return song_.master_gain_db; }
    double masterPeak() const noexcept { return master_peak_; }
    double masterMeter() const { return meterFraction(master_peak_); }
    QVariantList meters() const;
    // A peak as the fraction of a meter's bar to light: its decibels mapped
    // onto the last 60 dB.
    static double meterFraction(double peak);
    bool canUndo() const;
    bool canRedo() const;
    // Each names one step, read when asked: never a copy kept beside history.
    QString undoLabel() const;
    QString redoLabel() const;
    // Every step of history (features/undo_history.feature), as a tree: an
    // edit made after an undo starts a branch beside the steps undone, which
    // stay. Each entry is {id, label, time, depth, current, onPath}: depth
    // counts the branches it is off the first line, onPath says it lies
    // between the start and where the song is now, in the order they were
    // made, the start first.
    Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)
    QVariantList history() const;
    // Puts the song as it was at step `id`, whatever branch it is on; one
    // undo from there goes to the step before it.
    Q_INVOKABLE bool jumpToHistory(qint64 id);
    bool dirty() const noexcept { return state_id_ != saved_id_ || versions_changed_; }
    QString notes() const;
    Q_INVOKABLE void setNotes(const QString& text);
    QVariantList versionRows() const;
    QVariantMap songFigures() const;
    // Whether the song now is already saved as a version, exactly.
    bool songIsAVersion(const std::string& snapshot) const;
    // The versions as the project file keeps them, oldest first. They are not
    // the song's history: undo neither makes nor takes one away.
    const std::vector<blokkily::ProjectVersion>& versions() const noexcept { return versions_; }
    void setVersions(std::vector<blokkily::ProjectVersion> versions);
    void addVersion(blokkily::ProjectVersion version);
    bool removeVersion(int index);
    bool renameVersion(int index, const QString& name);
    // Puts `song` in place of the current one as one step of history, as a
    // restored version is: undo brings back the song it replaced.
    void restoreSong(blokkily::Song song);
    QString tuningName() const;
    QStringList tuningNames() const;
    int divisions() const noexcept { return song_.tuning.divisions(); }
    QString scaleName() const;
    QStringList scaleNames() const;
    int rootDegree() const noexcept { return song_.root_degree; }
    QString rootName() const;
    bool autoScale() const noexcept { return song_.auto_scale; }

    // How the score view writes a track's part of a section: the part's clef
    // ("Treble", "Bass", "Alto", "French violin", ...; a piano's two hands
    // read two clefs), the section's key in fifths, and its meter - the
    // song's meter where the section plays unless one is set, or none for
    // chant. They are the song's: saved with it, undone with it.
    // notationSettings reads {clef, keyFifths, timeBeats, timeUnit,
    // unmetered, meterSet}; an empty map when the part does not exist.
    Q_INVOKABLE QVariantMap notationSettings(int track, int section) const;
    // Changes any of clef, keyFifths, timeBeats with timeUnit, unmetered, or
    // meterSet false (back to the song's meter), as one step of undo. Every
    // value is checked first: false, and nothing changed, when one is not
    // valid or the part does not exist.
    Q_INVOKABLE bool setNotationSettings(int track, int section, const QVariantMap& settings);
    // As above; without its own step of undo when the caller has taken one
    // for a larger edit (an import).
    bool setNotationSettings(int track, int section, const QVariantMap& settings, bool own_step);

    Q_INVOKABLE void selectTrack(int track);
    // Opens pattern `pattern`: its section, with its track selected, so it is
    // the part the editors show.
    Q_INVOKABLE void selectPattern(int pattern);
    // Opens section `section` for the selected track.
    Q_INVOKABLE void selectSection(int section);
    Q_INVOKABLE void addTrack();
    // A new track that arrives already carrying an instrument, as one edit and
    // one rebuild of the audio graph rather than two.
    void addTrack(const blokkily::InstrumentSlot& instrument);
    // A new section, with an empty part for every track, as long as bar `bar`
    // of the song (the first bar when none is given), so a pattern made in a
    // 7/8 bar has fourteen steps. It is opened.
    Q_INVOKABLE void addPattern(int bar = -1);
    // Makes the open section `steps` sixteenths long (at least one, and as
    // many as the timeline holds), every part of it. Steps past the new end
    // are dropped; one step of history.
    Q_INVOKABLE bool setPatternSteps(int steps);
    // How far even sixteenths of the open pattern are delayed when they
    // play, 0 to 100. Every part of the section takes the same value. One
    // step of history; the engine is rebuilt so playback hears it.
    int patternSwing() const;
    bool swingVaries() const;
    // Every part of the open section swings by `percent`.
    Q_INVOKABLE bool setPatternSwing(int percent);
    // Only the selected track's part does.
    Q_INVOKABLE bool setPartSwing(int percent);
    // Section and track housekeeping. A copy of the open section, every
    // track's part of it, is how a variation is started; clearing empties
    // every part; deleting takes section `section` with its parts and clips.
    // A name is how a lane is found again.
    Q_INVOKABLE void duplicatePattern();
    Q_INVOKABLE void clearPattern();
    Q_INVOKABLE bool deletePattern(int section);
    Q_INVOKABLE bool deleteTrack(int track);
    // Moves track `from` to position `to`: its clips, parts, mixer strip,
    // instrument and effects go with it. One step of history; the running
    // instruments follow their tracks rather than loading again.
    Q_INVOKABLE bool moveTrack(int from, int to);
    // Empties the song for a producer to build up from nothing: one track
    // with no instrument, one empty pattern, and no clips, audio, effects,
    // returns, automation or modulators. The tempo, meter and tuning go back
    // to their defaults; the click stays, as a session setting.
    // One step of history, so UNDO brings everything back.
    Q_INVOKABLE void clearSong();
    // While structureChanged is being emitted for a deleted or moved track:
    // where each track before the change went (entry i is old track i's new
    // index, or empty for one removed). Null at any other time, so it can never be
    // applied to a later change.
    const std::vector<std::optional<std::size_t>>* pendingTrackRemap() const {
        return track_remap_ ? &*track_remap_ : nullptr;
    }
    // Renames section `section` and every part of it.
    Q_INVOKABLE void renamePattern(int section, const QString& name);
    Q_INVOKABLE void renameTrack(int track, const QString& name);
    // The track's colour, "#rrggbb", or "" for the window's own for its
    // place. One step of history.
    Q_INVOKABLE void setTrackColour(int track, const QString& colour);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    // Mixer moves. These change how the song sounds without changing what it
    // plays, so they are reported separately and never rebuild the engine.
    Q_INVOKABLE void setTrackGain(int track, double decibels);
    Q_INVOKABLE void setTrackPan(int track, double pan);
    Q_INVOKABLE void toggleMute(int track);
    Q_INVOKABLE void toggleSolo(int track);
    Q_INVOKABLE void setMasterGain(double decibels);
    // Arm and input (item 2.5). Saved with the song, never a step of history,
    // and left alone by undo and redo (decision 5).
    Q_INVOKABLE void toggleArm(int track);
    Q_INVOKABLE void setArmed(int track, bool armed);
    // 0 hears every MIDI channel; 1..16 hears that one.
    // --- Arpeggiator (song_model_arpeggiator.cpp) -------------------------
    QVariantList arpeggiators() const;
    QStringList arpModes() const;
    QStringList arpRates() const;
    // Each is one step of history and reaches the engine live; false when
    // nothing changed or the value is out of range. Mode and rate by the
    // names arpModes and arpRates list; octaves 1..4; gate 0.05..1.
    Q_INVOKABLE bool setArpEnabled(int track, bool enabled);
    Q_INVOKABLE bool setArpMode(int track, const QString& mode);
    Q_INVOKABLE bool setArpRate(int track, const QString& rate);
    Q_INVOKABLE bool setArpOctaves(int track, int octaves);
    Q_INVOKABLE bool setArpGate(int track, double gate);
    Q_INVOKABLE bool setArpLatch(int track, bool latch);
    Q_INVOKABLE void setInputChannel(int track, int channel);
    // Steps the channel through ALL, 1 .. 16 and round, by `step`.
    Q_INVOKABLE void cycleInputChannel(int track, int step = 1);
    // How many samples earlier than the device reports a take is placed, on
    // top of its round trip: a correction for a device that misreports it.
    // Saved with the song, never history; held to +-kMaxRecordOffset.
    static constexpr int kMaxRecordOffset = 96000;
    int recordOffset() const noexcept { return static_cast<int>(song_.record_offset_samples); }
    Q_INVOKABLE void setRecordOffset(int samples);
    int armedCount() const;
    // --- Audio input (item 3.2; song_model_audio_input.cpp) -----------------
    // Like arm and channel, saved with the song and never history.
    int audioInputChannels() const noexcept { return audio_input_channels_; }
    void setAudioInputChannels(int channels);
    // What the track records and monitors: `channels` 0 makes it a MIDI
    // track again; 1 hears device input `first` (0-based), 2 the pair from it.
    Q_INVOKABLE void setAudioInput(int track, int first, int channels);
    // Steps the strip's input chip: MIDI, IN 1-2, IN 1, IN 2, IN 3-4, ...
    Q_INVOKABLE void cycleAudioInput(int track, int step = 1);
    // Steps the monitor through automatic (while armed), on and off.
    Q_INVOKABLE void cycleMonitor(int track, int step = 1);
    // What the chips say: "MIDI", "IN 1-2", "IN 3"; "MON AUTO", "MON", "MON OFF".
    static QString audioInputText(const blokkily::TrackInput& input);
    static QString monitorText(const blokkily::TrackInput& input);
    // Recordings moved into a project's audio folder on save (decision 8):
    // every file the song, and every step of its history, names at a key of
    // `moved` now names the value. Not a step of history.
    void relocateAudioFiles(const std::map<std::filesystem::path, std::filesystem::path>& moved);
    // Arrangement editing. placeClip puts the open section's part for that
    // track on that track alone; placeSection puts the open section on every
    // track free at that bar, which is what pressing an empty bar does. A
    // filled bar is opened rather than erased — the right button takes a clip
    // away.
    Q_INVOKABLE void placeClip(int track, int bar);
    Q_INVOKABLE void placeSection(int bar);
    Q_INVOKABLE bool removeClip(int track, int bar);
    Q_INVOKABLE void toggleClip(int track, int bar);
    // Opens whatever clip covers that cell: selects its track and the section
    // its part belongs to. Returns the part's pattern index, or -1 when the
    // cell is empty.
    Q_INVOKABLE int openClip(int track, int bar);
    // How many times the clip covering that bar runs back-to-back. Lengthening
    // a clip is not the same as placing another of the same pattern — each
    // repetition is the next loop for probability and loop conditions.
    Q_INVOKABLE bool setClipRepeats(int track, int bar, int repeats);
    // Lengthens the clip starting at `startBar` so that it ends with `bar`:
    // the repeats are worked out from its pattern's own length, which need
    // not be one bar.
    Q_INVOKABLE bool extendClipToBar(int track, int startBar, int bar);
    // True while songChanged is being emitted for a strip move alone.
    [[nodiscard]] bool mixOnlyChange() const noexcept { return mix_only_; }
    // Moves the clip covering `bar` so it starts at `newBar` on the same track.
    Q_INVOKABLE bool moveClip(int track, int bar, int newBar);
    // Places a copy of the clip covering `bar` so it starts at `newBar` on
    // the same track, where the span it covers is free.
    Q_INVOKABLE bool copyClip(int track, int bar, int newBar);
    // Lays a copy of the clip covering `bar` out again straight after it,
    // from the first bar line at or after its end, and chooses the copy, so
    // pressing Ctrl+D again builds a run end to end. The copy's start bar,
    // or -1 when those bars are taken.
    Q_INVOKABLE int duplicateClip(int track, int bar);
    // The chosen clip. chooseClip chooses whichever clip covers `bar`, and
    // lets go when the bar is empty. The choice follows its clip when the
    // clip or its track moves, and is let go when the clip is gone, undo and
    // redo included.
    QVariantMap chosenClip() const;
    Q_INVOKABLE void chooseClip(int track, int bar);
    Q_INVOKABLE void clearChosenClip();
    // The clip covering `bar` of `track`, as chosenClip describes one, or an
    // empty map: what Ctrl+E, Ctrl+J and Ctrl+Shift+L act on with no clip
    // chosen.
    Q_INVOKABLE QVariantMap clipCovering(int track, int bar) const;
    // Splits the clip covering `bar` at the bar's start
    // (features/clip_split_and_join.feature), one step of history, and
    // chooses the piece from the cut on, so Delete then removes from here on.
    // False, changing nothing, when no clip covers the bar or the bar is the
    // clip's first.
    Q_INVOKABLE bool splitClipAt(int track, int bar);
    // Joins the clip covering `bar` to the clip that starts where it ends,
    // when that one continues it (blokkily::join_clips), one step of history,
    // and chooses the joined clip. False, changing nothing, otherwise.
    Q_INVOKABLE bool joinClipWithNext(int track, int bar);
    // What Ctrl+J does: joinClipWithNext, else joins the clip it continues
    // to it. Straight after a split the piece from the cut is chosen, and
    // nothing continues it, so Ctrl+J then puts the clip back together.
    Q_INVOKABLE bool joinClipWithNeighbour(int track, int bar);
    // Copies the clip covering `bar` of `track` (its pattern, repeats and
    // length) for pasteClip; nothing is changed.
    Q_INVOKABLE bool copyClipToClipboard(int track, int bar);
    // Places the copied clip at `bar` of `track`: that track's part of the
    // copied clip's pattern, as long as the copy was, where the span is free.
    Q_INVOKABLE bool pasteClip(int track, int bar);
    bool clipCopied() const noexcept { return clip_clipboard_.has_value(); }
    Q_INVOKABLE bool hasClip(int track, int bar) const;
    // Timebase edits (plan F-A). Each is one step of history; a tempo dragged
    // on a readout is one step however many moves it makes.
    // Sets the tempo of the tempo point in effect at `atTick`.
    Q_INVOKABLE bool setTempoAt(double bpm, double atTick = 0.0);
    // Adds or replaces the tempo point at `atTick`; `ramp` glides from it to
    // the next point.
    Q_INVOKABLE bool setTempoPoint(double atTick, double bpm, bool ramp = false);
    Q_INVOKABLE bool removeTempoPoint(double atTick);
    // The tempo sounding at a tick of the song, ramps included.
    Q_INVOKABLE double bpmAt(double atTick) const;
    // Makes num/den take effect from `bar`. Clips and tempo points keep their
    // bar numbers (decision 9).
    Q_INVOKABLE bool setMeter(int bar, int numerator, int denominator);
    // Tuning and scale moves. They change how the session is written and read,
    // never the notes already in it: a pattern keeps the pitches it was played
    // at, so changing tuning re-reads the music rather than rewriting it.
    Q_INVOKABLE void setTuning(const QString& name);
    Q_INVOKABLE void setScale(const QString& name);
    Q_INVOKABLE void setRootDegree(int degree);
    Q_INVOKABLE void toggleAutoScale();
    // What an instrument must be told to sound a degree, and what that degree
    // is called. The keyboards and the editors both ask through here so a note
    // has one name everywhere.
    Q_INVOKABLE QString degreeName(int degree) const;
    QString pitchName(int key, double cents) const;
    [[nodiscard]] blokkily::TunedPitch pitchForDegree(int degree) const;
    // The degree a played one becomes once the scale has its say.
    [[nodiscard]] int snapDegree(int degree) const;
    // What an effect is called in the racks, so every reader names it alike.
    [[nodiscard]] QString effectLabel(const blokkily::PluginSlot& slot) const;

    // --- Audio clips (song_model_audio.cpp) ---------------------------------
    // Every edit names its clip by AudioClip::id, which survives other clips
    // being added or removed; each is one step of history, and a drag wrapped
    // in beginGesture()/endGesture() is one step however many moves it makes.
    // Ticks are song ticks; frames are counted at the clip's file rate.
    QVariantList audioClips() const;
    int missingAudioFiles() const;
    // A new track with no instrument, named for the audio it will hold.
    // Returns its index.
    Q_INVOKABLE int addAudioTrack();
    // Places the whole of `file` on `track` from `start`: one step of history
    // that adds the file (unless the song already lists it) and the clip.
    // Returns the new clip's id, or 0 when the track or file is not valid.
    blokkily::AudioClipId addAudioClip(const blokkily::AudioFileRef& file, int track,
                                       blokkily::Tick start);
    // Moves a clip so it starts at `tick` on `track` (the same length of
    // file, the same fades).
    Q_INVOKABLE bool moveAudioClip(qint64 id, double tick, int track);
    // Moves the clip's start edge to `tick`, keeping its end where it is: the
    // file under the edge is revealed or hidden, never shifted in time.
    Q_INVOKABLE bool trimAudioClipStart(qint64 id, double tick);
    // Moves the clip's end edge to `tick`, keeping its start.
    Q_INVOKABLE bool trimAudioClipEnd(qint64 id, double tick);
    // The fade-in ends at `tick`; the fade-out begins at `tick`.
    Q_INVOKABLE bool setAudioClipFadeIn(qint64 id, double tick);
    Q_INVOKABLE bool setAudioClipFadeOut(qint64 id, double tick);
    Q_INVOKABLE bool setAudioClipGain(qint64 id, double decibels);
    Q_INVOKABLE bool removeAudioClip(qint64 id);
    // One clip as audioClips lists it, or an empty map.
    Q_INVOKABLE QVariantMap audioClip(qint64 id) const;
    // Which of the song's files the controller could not load as the song
    // expects them, indexed like Song::audio_files.
    void setMissingAudio(std::vector<bool> missing);
    // Clip warp (item 3.6): follow the tempo map from `sourceBpm` (0: not
    // known), stretch by `ratio`, shift by `semitones` and `cents`. One step
    // of history; false, changing nothing, when a value is out of range.
    Q_INVOKABLE bool setAudioClipWarp(qint64 id, bool follow, double sourceBpm, double ratio,
                                      int semitones, double cents);
    // The warped clips whose rendition the controller is still rendering:
    // each row says `rendering` while it is.
    void setRenderingClips(std::vector<blokkily::AudioClipId> clips);

    // --- Effects (song_model_effects.cpp) -----------------------------------
    QVariantMap rack() const;
    bool masterRacked() const;
    QVariantList returns() const;
    QVariantList returnMeters() const;
    QVariantList sendLevels() const;
    QVariantList returnMix() const;
    // The bus whose inserts the rack shows (its slot is meaningless).
    [[nodiscard]] blokkily::ProcessorAddress rackBus() const;
    // Points the rack at "track", "return" or "master" `bus`. Choosing a
    // track selects it too.
    Q_INVOKABLE void selectRack(const QString& kind, int bus);
    // Graph edits: each is one step of history and rebuilds the engine.
    bool addInsert(blokkily::BusKind kind, int bus, const blokkily::PluginSlot& plugin);
    bool addInsertToRack(const blokkily::PluginSlot& plugin);
    Q_INVOKABLE bool removeInsert(const QString& kind, int bus, int slot);
    // What a step lock on `track` can target, in slot order: "INSTRUMENT"
    // (slot -1), then each insert effect as "FX 1 · <name>" (slot 0..).
    Q_INVOKABLE QStringList lockTargets(int track) const;
    // The same, each as {name, kind, bus, slot}, followed by every return's
    // inserts ("RETURN A · FX 1 · <name>", kind "return") and the master's
    // ("MASTER · FX 1 · <name>", kind "master"), which any track's steps can
    // lock.
    Q_INVOKABLE QVariantList lockTargetChoices(int track) const;
    Q_INVOKABLE int addReturn();
    Q_INVOKABLE bool removeReturn(int bus);
    // Mixer moves: live on the running engine, never a rebuild.
    Q_INVOKABLE bool setInsertBypass(const QString& kind, int bus, int slot, bool bypass);
    // A send is created by giving it a level; -96 dB or below is silent.
    Q_INVOKABLE void setSendLevel(int track, int bus, double decibels);
    Q_INVOKABLE void setSendPreFader(int track, int bus, bool pre);
    Q_INVOKABLE void setReturnGain(int bus, double decibels);
    Q_INVOKABLE void setReturnPan(int bus, double pan);
    Q_INVOKABLE void toggleReturnMute(int bus);
    void setReturnMeters(const std::vector<float>& peaks);

    // --- Metronome and count-in (song_model_metronome.cpp, item 3.7) --------
    // Session settings, like arm and input: each reaches the running engine
    // at once (metronomeChanged), none is a step of history.
    bool metronomeOn() const noexcept { return song_.metronome.enabled; }
    double metronomeLevelDb() const noexcept { return song_.metronome.level_db; }
    int countInBars() const noexcept { return song_.metronome.count_in_bars; }
    Q_INVOKABLE void setMetronomeOn(bool on);
    Q_INVOKABLE void toggleMetronome();
    // Clamped to -60 .. +6 dB.
    Q_INVOKABLE void setMetronomeLevelDb(double decibels);
    // Clamped to 0 .. 4 bars.
    Q_INVOKABLE void setCountInBars(int bars);
    // Steps the count-in through 0, 1, 2, 3, 4 and round, by `step`.
    Q_INVOKABLE void cycleCountIn(int step = 1);

    // --- Arrangement loop (song_model_loop.cpp) -----------------------------
    bool loopEnabled() const noexcept { return song_.loop.enabled; }
    int loopStartBar() const;
    int loopEndBar() const;
    Q_INVOKABLE void setLoopEnabled(bool on);
    bool punch() const noexcept { return song_.loop.punch; }
    // On without a range, it takes the one the LOOP chip would.
    Q_INVOKABLE void setPunch(bool on);
    // Comping: `id` plays and the takes it overlaps are kept, comped out.
    // One step of history.
    Q_INVOKABLE bool chooseTake(qint64 id);
    // The take of `id`'s stack after the one that plays, or -1 for a clip
    // with no other take.
    Q_INVOKABLE qint64 nextTake(qint64 id) const;
    // Cuts every clip on `track` that spans `tick` in two there, so each
    // section can play a different take. How many were cut; one step.
    Q_INVOKABLE int splitTakes(int track, double tick);
    bool midiTakes() const noexcept { return song_.loop.midi_takes; }
    Q_INVOKABLE void setMidiTakes(bool on);
    // MIDI takes, by clip index (lanes() names it): `clip` plays and the
    // takes it overlaps are comped out (one step of history); the take after
    // the one that plays, or -1.
    Q_INVOKABLE bool chooseMidiTake(int clip);
    Q_INVOKABLE int nextMidiTake(int clip) const;
    Q_INVOKABLE void toggleLoop();
    Q_INVOKABLE void setLoopStartBar(int bar);
    Q_INVOKABLE void setLoopEndBar(int bar);
    // Loops bars [startBar, endBar) and turns LOOP on, or turns it off when
    // it already loops exactly those bars, so one key loops a stretch and
    // lets it go again.
    Q_INVOKABLE void toggleLoopOver(int startBar, int endBar);
    // toggleLoopOver for the bars of the clip covering `bar`, the bar a clip
    // ending part-way through included. False when no clip covers it.
    Q_INVOKABLE bool loopClip(int track, int bar);

    blokkily::Song& song() noexcept { return song_; }
    const blokkily::Song& song() const noexcept { return song_; }
    blokkily::Pattern& editPattern();
    const blokkily::Pattern& editPattern() const;
    void replace(blokkily::Song song);
    void setInstrument(int track, const blokkily::InstrumentSlot& slot);
    // A new state for the instrument a track already has, as one step of
    // history (moves sharing `merge` are one step, as for a fader). The
    // instrument is the same processor, so this is not a structure change:
    // the caller hands the state to the running processor itself.
    bool setInstrumentState(int track, std::vector<std::byte> state, const QString& merge = {});
    // Says that the tracks, their instruments, or the clips over them were
    // changed through `song()` directly. Several such changes made together
    // reach the editors and the engine as one, rather than as one rebuild per
    // track.
    void refreshStructure();
    void setMeters(const std::vector<float>& track_peaks, float master_peak);
    // Announces a change the audio engine has to be rebuilt for.
    void notifyStructureChanged();
    // Records the song as it is, before an edit changes it, so the edit can be
    // undone. Edits that arrive as a stream — a fader or a slider being dragged
    // — pass the same `merge` key for every move, and the whole gesture is
    // then one step of history rather than one per pixel.
    void checkpoint(const QString& merge = {});
    // A pointer gesture — a stroke drawn across the piano roll, a note dragged
    // up the tracker — is one step of history however many edits it makes.
    Q_INVOKABLE void beginGesture();
    Q_INVOKABLE void endGesture();
    // Makes the gesture just opened one step with the gesture before it,
    // when that one made the step the song is at and nothing has been
    // edited since: the two presses of a double-click are one move.
    Q_INVOKABLE void continueLastGesture();
    // A gesture is open: what is edited now is part of its one step.
    [[nodiscard]] bool gestureOpen() const noexcept { return gesture_open_; }
    // The song on disk now matches the song in memory.
    void markSaved();
    // The song in memory is not on disk (a recovered copy): it is dirty until
    // it is saved, whatever its history says.
    void markUnsaved();
    // A new or freshly opened session has no history to go back through.
    void clearHistory();
    // Makes `song` the one being edited, from its first section and track,
    // without touching history.
    void install(blokkily::Song song);
    // A plugin's own window moved its parameters (item 2.6, decision 12):
    // `state` is what the instrument on `track` now holds. One gesture in the
    // plugin's window is one step of history. The engine already plays the
    // new state, so nothing is rebuilt or recompiled. False, and no step,
    // when the state did not change.
    bool commitInstrumentState(int track, std::vector<std::byte> state);
    bool commitProcessorState(blokkily::ProcessorAddress where, std::vector<std::byte> state);
    void commitSongEdit(blokkily::Song song);
    int addParameterLane(int owner, blokkily::ProcessorAddress where, int parameter, double value);

    // --- Automation (song_model_automation.cpp) -----------------------------
    QVariantList automationLanes() const;
    int selectedLane() const;
    QStringList automationModes() const;
    // "OFF", "READ", "TOUCH", "LATCH" or "WRITE" (decision 3). One step of
    // history; the running engine is recompiled, never rebuilt.
    Q_INVOKABLE bool setAutomationMode(int track, const QString& mode);
    Q_INVOKABLE void cycleAutomationMode(int track, int step = 1);
    Q_INVOKABLE QString automationMode(int track) const;
    // Whether moves of `track`'s strip and plugins are recorded while the
    // transport plays: its mode is touch, latch or write.
    [[nodiscard]] bool captures(int track) const;
    // Shows lane `lane` of the selected track in the editor.
    Q_INVOKABLE void selectLane(int lane);
    // A gain, pan or mute lane ("GAIN", "PAN", "MUTE") on `track`'s strip,
    // starting flat at the strip's value. Returns the lane's index (the
    // existing one when the strip already has that lane), or -1.
    Q_INVOKABLE int addAutomationLane(int track, const QString& kind);
    Q_INVOKABLE bool removeAutomationLane(int track, int lane);
    // Lane editing: every edit is one step of history (a drag wrapped in
    // beginGesture()/endGesture() is one step) and is recompiled into the
    // running engine. A point is kept between its neighbours' ticks, so the
    // lane stays in order, and its value inside the lane's range. Each
    // returns the point's index afterwards, or -1.
    Q_INVOKABLE int addAutomationPoint(int track, int lane, double tick, double value);
    Q_INVOKABLE int moveAutomationPoint(int track, int lane, int point, double tick,
                                        double value);
    Q_INVOKABLE bool removeAutomationPoint(int track, int lane, int point);
    // A take (item 3.1): one step of history covers everything recorded
    // between newTake() and the next newTake() - notes, lanes, and the moves
    // of the controls that were recorded. checkpointTake() records the song
    // before the take's first change, once. While `capturing` (the transport
    // plays), a strip move on a track whose mode records is part of the take
    // rather than a step of its own.
    void newTake();
    void checkpointTake();
    void setCapturing(bool capturing);

    // --- Modulation and sidechain (phase 2, waves 5.1 and 5.2) --------------
    int modulatorCount() const noexcept { return static_cast<int>(song_.modulators.size()); }
    QVariantList modulators() const;
    QStringList lfoShapes() const;
    QStringList lfoDivisions() const;
    // Adding or removing a modulator, a target or a key changes what is
    // routed where: one step of history, recompiled into the running engine
    // (never a rebuild). `kind` is lfo, macro or follower; the new
    // modulator's index, or -1 when the song holds as many as it can.
    Q_INVOKABLE int addModulator(const QString& kind);
    Q_INVOKABLE bool removeModulator(int modulator);
    // Aims a modulator at parameter `parameter` of the processor at
    // kind/bus/slot (slot -1 is a track's instrument), at half depth.
    Q_INVOKABLE bool addModulationTarget(int modulator, const QString& kind, int bus, int slot,
                                         int parameter);
    Q_INVOKABLE bool removeModulationTarget(int modulator, int target);
    // The follower's source track.
    Q_INVOKABLE bool setFollowerSource(int modulator, int track);
    // Live moves, like a fader: a step of history (a drag is one), reaching
    // the running engine without a recompile.
    Q_INVOKABLE void setModulatorShape(int modulator, const QString& shape);
    Q_INVOKABLE void setModulatorRate(int modulator, double hertz);
    // Tempo sync, live like the rate: on, one cycle lasts the division (1/4
    // when none was chosen) and follows the tempo map; off, the LFO runs
    // free at its rate. Choosing a division switches sync on.
    Q_INVOKABLE void setModulatorSync(int modulator, bool synced);
    Q_INVOKABLE void setModulatorDivision(int modulator, const QString& division);
    Q_INVOKABLE void setModulatorValue(int modulator, double value);
    Q_INVOKABLE void setModulationDepth(int modulator, int target, double depth);
    // The track keying the insert at kind/bus/slot, or -1 for none. Refused
    // (false, nothing changed) for a key the song could not play: the
    // insert's own track, or a loop of keys.
    Q_INVOKABLE bool setInsertSidechain(const QString& kind, int bus, int slot, int track);
    // What the processors the engine holds declare (wave 5.2), reported by
    // the controller after every rebuild: the inserts that take a sidechain
    // key (a CLAP or VST3 sidechain input), and how many aux outputs each
    // track's instrument has. The rack offers a key on those inserts and on
    // the built-in compressor; a strip offers + OUT on those instruments.
    // Not part of the song and not history: it says what is loaded.
    void setProcessorPorts(std::vector<blokkily::ProcessorAddress> keyable,
                           std::vector<int> instrument_outputs);
    [[nodiscard]] int instrumentOutputs(int track) const;
    // What the plugins the scan found call themselves ("Blokkily Test
    // Effect"), keyed by format and file (and identifier, for a file that
    // holds several), so a rack row names an effect as the browser does
    // rather than by its file name. Names learned are kept: a plugin the
    // song holds stays named after a later scan lists fewer. Not history.
    void learnPluginNames(const QVariantList& plugins);
    // How a parameter lane names the parameter it moves: given by whoever
    // holds the running processors (AppController); empty when none can say,
    // and the lane falls back to the parameter's number.
    using ParameterNamer = std::function<QString(const blokkily::ProcessorAddress&, int)>;
    void setParameterNamer(ParameterNamer namer) { parameter_namer_ = std::move(namer); }
    // Breaks output `output` (1 is the first after the main one) of track
    // `track`'s instrument out to a mixer channel of its own (wave 5.2): a new
    // track, "<NAME> AUX n", fed by that output and selected, as one step of
    // history (the graph is rebuilt for the new track). An output already
    // broken out selects its channel. Returns the channel's index, or -1 when
    // the track has no instrument or its instrument no such output.
    Q_INVOKABLE int addInstrumentOutput(int track, int output);

    // --- Scene launcher (phase 2, wave 6.1) ----------------------------------
    // The grid is part of the song: every edit is one step of history, saved
    // with the project, and recompiled into the running engine (never a
    // rebuild). Launching and stopping are the controller's (AppController).
    QVariantList launcherScenes() const;
    QString launcherQuantization() const;
    QStringList launchQuantizations() const;
    QStringList followActions() const;
    // A new scene at the bottom, named "SCENE n"; its index.
    Q_INVOKABLE int addScene();
    Q_INVOKABLE bool removeScene(int scene);
    Q_INVOKABLE bool renameScene(int scene, const QString& name);
    // The tempo launching the whole scene plays at, clamped to 20..300 BPM;
    // 0 or less gives the scene the song's own tempo again.
    Q_INVOKABLE bool setSceneTempo(int scene, double bpm);
    // Puts pattern `pattern` in a cell (keeping the cell's other settings),
    // or empties it.
    Q_INVOKABLE bool setLauncherCell(int scene, int track, int pattern);
    Q_INVOKABLE bool clearLauncherCell(int scene, int track);
    // A cell's loops before its follow action (0: for ever, up to 64), its
    // follow action and its launch quantization, by the names above.
    Q_INVOKABLE bool setCellRepeats(int scene, int track, int repeats);
    Q_INVOKABLE bool setCellFollow(int scene, int track, const QString& follow);
    Q_INVOKABLE bool setCellQuantization(int scene, int track, const QString& quantization);
    Q_INVOKABLE bool setLauncherQuantization(const QString& quantization);
    // Prints a take the launcher played into the arrangement (Song::
    // print_take): one step of history per take. False, changing nothing,
    // for a take the song cannot hold.
    bool printLauncherTake(const blokkily::LauncherTake& take);

signals:
    void clipboardChanged();
    void chosenClipChanged();
    void songChanged();
    // songChanged for anything but a fader, pan, mute or solo move. What
    // carries no strip readout is notified by this, so a fader dragged across
    // a full song no longer re-reads every pattern, clip and section into the
    // interface on each pointer move.
    void arrangementChanged();
    // Raised only when the arrangement itself changed, so the audio engine is
    // rebuilt for a new clip or instrument but not for a fader move.
    void structureChanged();
    void mixChanged();
    void metersChanged();
    // The session changed tuning, scale, or root. Every projection that names
    // or draws a pitch re-reads itself from this.
    void tuningChanged();
    // A part's clef, or a section's key or meter for the score, changed.
    void notationChanged();
    void historyChanged();
    // What undo or redo would take may read differently: with every change
    // of history, and once more after each edit has landed, since a step is
    // made before the edit it holds (SongModel::nameStepsOnceEditLands).
    void stepNamesChanged();
    void notesChanged();
    void versionsChanged();
    // The tempo or meter map changed. Also covered by songChanged.
    void timebaseChanged();
    // Undo or redo gave these tracks back an earlier state of the instrument
    // they still carry (the same format, file and identifier). Raised after
    // the song holds the restored states and before structureChanged, so the
    // running processors can be given them while they are still the ones the
    // engine plays.
    void instrumentStatesRestored(const QList<int>& tracks);
    void processorStatesRestored();
    // The audio clips, or which of their files are missing, changed.
    void audioClipsChanged();
    // A track was armed or disarmed, or its input changed: where played notes
    // go. Also covered by songChanged.
    void inputChanged();
    // A strip control of `track` was moved from the interface: `control` 0
    // gain (dB), 1 pan, 2 mute (0/1), from `previous` to `value`. The
    // controller hands it to the engine, where automation records it.
    void stripMoved(int track, int control, double value, double previous);
    // The metronome or count-in settings changed (item 3.7).
    void metronomeChanged();
    void loopChanged();
    // A modulator, one of its targets, or a live value of one changed.
    void modulationChanged();

private:
    [[nodiscard]] blokkily::AudioClip* findAudioClip(qint64 id);
    [[nodiscard]] const blokkily::AudioClip* findAudioClip(qint64 id) const;
    [[nodiscard]] QVariantMap audioClipRow(const blokkily::AudioClip& clip) const;
    std::vector<bool> missing_audio_;
    int audio_input_channels_ = 2;
    std::vector<blokkily::AudioClipId> rendering_clips_;
    std::vector<blokkily::ProcessorAddress> keyable_inserts_;
    std::vector<int> instrument_outputs_;
    std::map<std::string, QString> plugin_names_;
    ParameterNamer parameter_namer_;
    [[nodiscard]] bool validTrack(int track) const;
    bool editArpeggiator(int track, const std::function<void(blokkily::Arpeggiator&)>& edit);
    [[nodiscard]] blokkily::Modulator* modulatorAt(int modulator);
    // The cell of the grid, when the scene and the track exist.
    [[nodiscard]] bool validCell(int scene, int track) const;
    // The insert chain of a bus, or nullptr when there is no such bus.
    std::vector<blokkily::EffectSlot>* chainAt(blokkily::BusKind kind, int bus);
    // A track's send to a return, made (silent) when `create` and missing.
    blokkily::Send* sendAt(int track, int bus, bool create);
    // A track's sends as its strip shows them: one entry per return.
    QVariantList sendsOf(std::size_t track) const;
    // The clip covering a bar on a track, if any. One definition of coverage,
    // shared by the lanes projection and by editing.
    [[nodiscard]] const blokkily::Clip* clipAt(int track, int bar) const;
    [[nodiscard]] blokkily::Clip* clipAt(int track, int bar);

    // One entry of history: the whole song, and which state of it this was,
    // so returning to the saved state is recognised as clean.
    struct Snapshot {
        blokkily::Song song;
        int current_section = 0;
        int selected_track = 0;
        std::uint64_t id = 0;
    };
    Snapshot snapshot() const;
    void restore(Snapshot snapshot);
    // Gives the tracks of `restored` the arm and input the same tracks have
    // in `live`, so a step of history never arms or disarms anything.
    static void keepInputs(const blokkily::Song& live, blokkily::Song& restored);

    blokkily::Song song_;
    // The open section; the editors show its part for the selected track.
    int current_section_ = 0;
    int selected_track_ = 0;
    std::vector<float> peaks_;
    std::optional<std::vector<std::optional<std::size_t>>> track_remap_;
    // The clip copied for pasting, and the section its pattern is a part of
    // (none in a song without sections, where it pastes on its own track).
    std::optional<blokkily::Clip> clip_clipboard_;
    std::optional<std::size_t> clip_clipboard_section_;
    // The chosen clip, named by its track and the tick it starts on: a clip
    // has no id, and no two clips that play start together on one track.
    struct ClipChoice {
        int track = 0;
        blokkily::Tick start = 0;
    };
    std::optional<ClipChoice> chosen_clip_;
    // The clip the choice names, or nullptr once no clip that plays starts
    // there any more.
    [[nodiscard]] const blokkily::Clip* chosenClipInSong() const;
    // {track, startBar, bars} of a clip of `track`, as chosenClip reads.
    [[nodiscard]] QVariantMap describeClip(int track, const blokkily::Clip& clip) const;
    // The bar after the last bar the clip sounds in.
    [[nodiscard]] int endBarOf(const blokkily::Clip& clip) const;
    // Chooses the clip of `track` starting at `start`, whatever else covers
    // that bar.
    void chooseClipStartingAt(int track, blokkily::Tick start);
    // After a change to the clips or the tracks: the choice follows a track
    // that moved and is let go when its clip is gone.
    void keepChosenClipTruthful();
    // Joins clip `tail` onto clip `head` of `track`, one step of history,
    // and chooses the joined clip. The pair must pass can_join_clips.
    void joinPair(int track, std::size_t head, std::size_t tail);
    // Whether ticks [start, start + span) of `track` are free of every clip
    // but `ignore`.
    [[nodiscard]] bool spanFree(int track, blokkily::Tick start, blokkily::Tick span,
                                const blokkily::Clip* ignore = nullptr) const;
    float master_peak_ = 0.0F;
    std::vector<float> return_peaks_;
    // Which chain the effect rack edits; a track rack follows the selection.
    blokkily::BusKind rack_kind_ = blokkily::BusKind::track;
    int rack_return_ = 0;
    // The history tree, by state id: each step's song as it was when it was
    // last left (the one the song is at now is stored when it is left), the
    // step before it, the ones made after it, and which of those redo takes.
    struct HistoryNode {
        std::optional<std::uint64_t> parent;
        std::vector<std::uint64_t> children;
        std::optional<std::uint64_t> next;
        Snapshot snapshot;
        bool stored = false;
        qint64 made = 0;
        // The step CLEAR made, which says so itself (stepLabel).
        bool cleared_song = false;
    };
    std::map<std::uint64_t, HistoryNode> history_;
    // Stores the song as it is now in its step, before leaving it.
    void leaveCurrentStep();
    // Goes to step `id` (stored), keeping redo pointed along the way back.
    void enterStep(std::uint64_t id);
    // What step `id` changed, in a few words (undoLabel, redoLabel, history).
    [[nodiscard]] QString stepLabel(std::uint64_t id) const;
    // The song as it is at step `id` of history, the live song for the
    // step it is at now.
    const blokkily::Song& songAtStep(std::uint64_t id) const;
    // Lets the oldest steps off the current line go once history is too long.
    void pruneHistory();
    // Starts history afresh at the song as it is.
    void resetHistory();
    std::vector<blokkily::ProjectVersion> versions_;
    // Each version's figures, read once from its text (versions_ order).
    mutable std::vector<QVariantMap> version_figures_;
    // A version saved, renamed or removed since the project was saved.
    bool versions_changed_ = false;
    std::uint64_t state_id_ = 0;
    std::uint64_t saved_id_ = 0;
    std::uint64_t next_id_ = 1;
    // A strip edit that belongs to the take being recorded, or a step of its
    // own.
    void checkpointStrip(int track, const QString& merge);
    // songChanged for a strip move: the song's rows carry new readouts, but
    // no pattern, clip or track was touched, so the editors keep what they
    // show rather than rebuilding every projection per pointer move.
    void emitMixMove();
    bool mix_only_ = false;
    // The arrangement's projections, built once per change to the song's
    // structure (lanes(), barLayout()). Every songChanged and timebaseChanged
    // goes out through these, which drop them first.
    void announceSelection();
    void announceSong();
    void announceTimebase();
    mutable std::optional<QVariantList> lanes_cache_;
    // tracks(), read by every mixer strip and arrangement row: built once
    // per songChanged, not once per read (a fader drag read it 4T times).
    mutable std::optional<QVariantList> tracks_cache_;
    mutable int current_part_hint_ = 0; // currentPattern()'s last answer, checked before use
    mutable std::optional<QVariantList> bar_layout_cache_;
    int selected_lane_ = 0;
    bool take_recorded_ = false;
    bool capturing_ = false;
    QString last_merge_;
    bool gesture_open_ = false;
    bool gesture_recorded_ = false;
    // The step the last gesture made, if it made one (continueLastGesture).
    std::optional<std::uint64_t> last_gesture_step_;
    // A step is made before its edit lands, and a stroke or a fader drag goes
    // on changing the step it made: the names of the steps either side are
    // said again once the event loop turns, one signal however many edits.
    void nameStepsOnceEditLands();
    bool step_names_pending_ = false;
    QElapsedTimer merge_clock_;
};
