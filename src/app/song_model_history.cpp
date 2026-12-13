#include "song_model.hpp"

#include "blokkily/audio/mixer.hpp"

#include <QDateTime>
#include <QFileInfo>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>

namespace {
// How far back history reaches. Each step holds a whole song, which is small
// next to a minute of audio, so a generous limit costs little.
constexpr std::size_t history_limit = 200;
// Moves of one control closer together than this are one gesture.
constexpr qint64 merge_window_ms = 1200;
} // namespace

SongModel::Snapshot SongModel::snapshot() const {
    return {song_, current_section_, selected_track_, state_id_};
}

void SongModel::restore(Snapshot snapshot) {
    // Tracks that keep their instrument but get an earlier state of it back.
    QList<int> restored_states;
    const auto& before = song_.tracks;
    const auto& after = snapshot.song.tracks;
    for (std::size_t track = 0; track < std::min(before.size(), after.size()); ++track) {
        const auto& was = before[track].instrument;
        const auto& now = after[track].instrument;
        if (!now.format.empty() && was.format == now.format && was.path == now.path &&
            was.identifier == now.identifier && was.state != now.state)
            restored_states.push_back(static_cast<int>(track));
    }
    // Arm and input are how the session is wired, not what it plays: a step
    // of history keeps them as they are now (decision 5).
    keepInputs(song_, snapshot.song);
    // The click and the count-in are session settings too (item 3.7).
    snapshot.song.metronome = song_.metronome;
    // Only a step that brings a track back or takes one away can change which
    // tracks are armed.
    const bool inputs_differ = [&] {
        if (snapshot.song.tracks.size() != song_.tracks.size()) return true;
        for (std::size_t index = 0; index < song_.tracks.size(); ++index)
            if (!(snapshot.song.tracks[index].input == song_.tracks[index].input)) return true;
        return false;
    }();
    // A step of history says nothing of where tracks went, so the chosen
    // clip is known again by the part it plays: on the same track and bar
    // after a track move is undone sits another track's clip, not this one.
    // A track brought back or taken away renumbers the parts as well, so
    // then nothing says the clip found there is the one that was chosen.
    const auto* chosen = chosenClipInSong();
    const auto chosen_pattern = chosen != nullptr ? std::optional{chosen->pattern} : std::nullopt;
    const auto tracks_before = song_.tracks.size();
    song_ = std::move(snapshot.song);
    const auto* chosen_now = chosenClipInSong();
    const bool choice_stands = chosen_now != nullptr && chosen_now->pattern == chosen_pattern &&
                               song_.tracks.size() == tracks_before;
    current_section_ = qBound(0, snapshot.current_section,
                              std::max(0, static_cast<int>(song_.sections.size()) - 1));
    selected_track_ = qBound(0, snapshot.selected_track,
                             static_cast<int>(song_.tracks.size()) - 1);
    state_id_ = snapshot.id;
    // Let go only now, with the selection back in range for whoever listens.
    if (!choice_stands) clearChosenClip();
    peaks_.assign(song_.tracks.size(), 0.0F);
    // A step taken back cannot be merged with the next move of a control,
    // and a gesture still open records itself again from here.
    last_merge_.clear();
    gesture_recorded_ = false;
    emit tuningChanged();
    emit mixChanged();
    announceTimebase();
    if (!restored_states.isEmpty()) emit instrumentStatesRestored(restored_states);
    emit processorStatesRestored();
    if (inputs_differ) emit inputChanged();
    notifyStructureChanged();
    emit historyChanged();
    emit notesChanged();
}

void SongModel::beginGesture() {
    gesture_open_ = true;
    gesture_recorded_ = false;
    // A new gesture is a new step of history, however soon it follows the
    // last move of the same control.
    last_merge_.clear();
}

void SongModel::endGesture() {
    last_gesture_step_ = gesture_open_ && gesture_recorded_ ? std::optional{state_id_} : std::nullopt;
    gesture_open_ = false;
    gesture_recorded_ = false;
}

void SongModel::continueLastGesture() {
    if (gesture_open_ && !gesture_recorded_ && last_gesture_step_ == state_id_) gesture_recorded_ = true;
}

void SongModel::checkpoint(const QString& merge) {
    nameStepsOnceEditLands();
    if (gesture_open_) {
        if (gesture_recorded_) return;
        gesture_recorded_ = true;
    }
    if (!merge.isEmpty() && merge == last_merge_ && merge_clock_.isValid() &&
        merge_clock_.elapsed() < merge_window_ms) {
        merge_clock_.restart();
        return;
    }
    // The song as it is now is the step being left; the edit about to be
    // made is a new step after it, beside any made after it before and
    // undone, which stay to be gone back to.
    leaveCurrentStep();
    const auto parent = state_id_;
    state_id_ = next_id_++;
    auto& node = history_[state_id_];
    node.parent = parent;
    node.made = QDateTime::currentMSecsSinceEpoch();
    history_[parent].children.push_back(state_id_);
    history_[parent].next = state_id_;
    pruneHistory();
    last_merge_ = merge;
    merge_clock_.restart();
    // A new step for the history to list, whether or not undo or redo
    // became possible.
    emit historyChanged();
}

void SongModel::nameStepsOnceEditLands() {
    if (step_names_pending_) return;
    step_names_pending_ = true;
    QMetaObject::invokeMethod(
        this,
        [this] {
            step_names_pending_ = false;
            emit stepNamesChanged();
        },
        Qt::QueuedConnection);
}

void SongModel::resetHistory() {
    history_.clear();
    auto& root = history_[state_id_];
    root.made = QDateTime::currentMSecsSinceEpoch();
}

void SongModel::leaveCurrentStep() {
    if (history_.find(state_id_) == history_.end()) resetHistory();
    auto& node = history_[state_id_];
    node.snapshot = snapshot();
    node.stored = true;
}

void SongModel::enterStep(std::uint64_t id) {
    // Redo from anywhere before it leads back along the way it was reached.
    for (auto at = id; history_[at].parent; at = *history_[at].parent)
        history_[*history_[at].parent].next = at;
    auto target = history_[id].snapshot;
    restore(std::move(target));
}

bool SongModel::canUndo() const {
    const auto found = history_.find(state_id_);
    return found != history_.end() && found->second.parent.has_value();
}

bool SongModel::canRedo() const {
    const auto found = history_.find(state_id_);
    return found != history_.end() && found->second.next.has_value();
}

bool SongModel::undo() {
    if (!canUndo()) return false;
    const auto from = state_id_;
    const auto to = *history_[from].parent;
    leaveCurrentStep();
    history_[to].next = from;
    enterStep(to);
    return true;
}

bool SongModel::redo() {
    if (!canRedo()) return false;
    const auto to = *history_[state_id_].next;
    leaveCurrentStep();
    enterStep(to);
    return true;
}

bool SongModel::jumpToHistory(qint64 id) {
    const auto target = static_cast<std::uint64_t>(id);
    const auto found = history_.find(target);
    if (found == history_.end() || target == state_id_) return found != history_.end();
    leaveCurrentStep();
    if (!history_[target].stored) return false;
    enterStep(target);
    return true;
}

void SongModel::pruneHistory() {
    if (history_.size() <= history_limit) return;
    // The line from the start to where the song is now is kept longest.
    std::set<std::uint64_t> line;
    for (std::optional<std::uint64_t> at = state_id_; at; at = history_[*at].parent) line.insert(*at);
    while (history_.size() > history_limit) {
        // The oldest step off that line with nothing made after it goes first.
        std::optional<std::uint64_t> oldest;
        for (const auto& [id, node] : history_)
            if (!line.contains(id) && node.children.empty() &&
                (!oldest || node.made < history_[*oldest].made))
                oldest = id;
        if (oldest) {
            const auto parent = history_[*oldest].parent;
            if (parent) {
                auto& siblings = history_[*parent].children;
                std::erase(siblings, *oldest);
                if (history_[*parent].next == oldest) history_[*parent].next.reset();
            }
            history_.erase(*oldest);
            continue;
        }
        // Only the line is left: its first step goes, and what follows it on
        // the line starts history.
        const auto first = *std::find_if(line.begin(), line.end(),
                                         [this](auto id) { return !history_[id].parent; });
        const auto& children = history_[first].children;
        const auto after = std::find_if(children.begin(), children.end(),
                                        [&line](auto id) { return line.contains(id); });
        if (after == children.end()) break;
        const auto successor = *after;
        // Its other branches go with it.
        std::vector<std::uint64_t> doomed{first};
        for (const auto child : children)
            if (child != successor) doomed.push_back(child);
        for (std::size_t index = 0; index < doomed.size(); ++index) {
            const auto id = doomed[index];
            if (id != first)
                for (const auto child : history_[id].children) doomed.push_back(child);
        }
        for (const auto id : doomed) history_.erase(id);
        line.erase(first);
        history_[successor].parent.reset();
    }
}

namespace {
// How many notes sound in the song's patterns: a chord is one for each of
// its voices, so a voice added to a step that already plays is a note added.
std::size_t notes_in(const blokkily::Song& song) {
    std::size_t notes = 0;
    for (const auto& slot : song.patterns)
        for (const auto& trigger : slot.pattern.events())
            if (const auto* chord = std::get_if<blokkily::Chord>(&trigger.musical_data))
                notes += std::max<std::size_t>(1, chord->intervals.size());
            else
                ++notes;
    return notes;
}

// How long one clip sounds for, its repeats and trims taken in.
blokkily::Tick span_of(const blokkily::Song& song, const blokkily::Clip& clip) {
    return clip.pattern < song.patterns.size() ? clip.span(song.patterns[clip.pattern].pattern.length()) : 0;
}

// How long every clip of the song sounds for, added up. A split or a join
// changes how many clips there are but not this; placing or removing one does.
blokkily::Tick clip_time(const blokkily::Song& song) {
    blokkily::Tick total = 0;
    for (const auto& clip : song.clips) total += span_of(song, clip);
    return total;
}

// Whether two racks of inserts are set the same: the same effects, bypassed
// and set alike. A plugin's state blob is left out, since it is captured
// afresh with any step and would name every step after the effect.
bool same_rack(const std::vector<blokkily::EffectSlot>& before, const std::vector<blokkily::EffectSlot>& after) {
    return std::ranges::equal(before, after, [](const blokkily::EffectSlot& was, const blokkily::EffectSlot& now) {
        return was.bypass == now.bypass && was.parameters == now.parameters && was.sidechain == now.sidechain;
    });
}

// What changed among the clips, or nothing when they are as they were. Read
// from the clips' own repeats and trims, not from how long they sound: a
// pattern made longer lengthens its clips without one of them being touched.
QString describe_clip_change(const blokkily::Song& before, const blokkily::Song& after) {
    if (after.clips.size() != before.clips.size()) {
        const bool same_time = clip_time(after) == clip_time(before);
        if (after.clips.size() > before.clips.size())
            return same_time ? SongModel::tr("Clip split") : SongModel::tr("Clip placed");
        return same_time ? SongModel::tr("Clips joined") : SongModel::tr("Clip removed");
    }
    for (std::size_t index = 0; index < after.clips.size(); ++index) {
        const auto& was = before.clips[index];
        const auto& now = after.clips[index];
        if (now.start != was.start || now.track != was.track) return SongModel::tr("Clip moved");
        if (now.repeats == was.repeats && now.length == was.length && now.offset == was.offset) continue;
        return span_of(after, now) > span_of(before, was) ? SongModel::tr("Clip lengthened")
                                                           : SongModel::tr("Clip shortened");
    }
    return {};
}

// What changed on one track's strip, wiring or rack, or nothing.
QString describe_track_change(const blokkily::Track& was, const blokkily::Track& now) {
    const auto name = QString::fromStdString(now.name);
    if (!(was.instrument.format == now.instrument.format && was.instrument.path == now.instrument.path &&
          was.instrument.identifier == now.instrument.identifier))
        return SongModel::tr("%1 instrument changed").arg(name);
    if (was.inserts.size() != now.inserts.size())
        return now.inserts.size() > was.inserts.size() ? SongModel::tr("%1 effect added").arg(name)
                                                       : SongModel::tr("%1 effect removed").arg(name);
    if (!same_rack(was.inserts, now.inserts)) return SongModel::tr("%1 effect changed").arg(name);
    if (!(was.mix == now.mix)) return SongModel::tr("%1 mix changed").arg(name);
    if (was.sends != now.sends) return SongModel::tr("%1 send changed").arg(name);
    if (!(was.arp == now.arp)) return SongModel::tr("%1 arpeggiator changed").arg(name);
    if (was.colour != now.colour) return SongModel::tr("%1 colour changed").arg(name);
    if (!(was.automation == now.automation)) return SongModel::tr("%1 automation edited").arg(name);
    if (was.automation_mode != now.automation_mode) return SongModel::tr("%1 automation mode changed").arg(name);
    if (was.frozen != now.frozen) return now.frozen ? SongModel::tr("%1 frozen").arg(name)
                                                    : SongModel::tr("%1 unfrozen").arg(name);
    if (!(was.source == now.source)) return SongModel::tr("%1 output changed").arg(name);
    return {};
}

// What one step changed, said in a few words a musician would use, read
// from the song before it and after it. The HISTORY panel lists steps by
// it, and UNDO and REDO name the step they would take by it.
QString describe_step(const blokkily::Song& before, const blokkily::Song& after) {
    if (after.tracks.size() != before.tracks.size())
        return after.tracks.size() > before.tracks.size() ? SongModel::tr("Track added")
                                                          : SongModel::tr("Track deleted");
    for (std::size_t index = 0; index < after.tracks.size(); ++index)
        if (after.tracks[index].name != before.tracks[index].name) {
            bool moved = false;
            for (const auto& track : before.tracks) moved = moved || track.name == after.tracks[index].name;
            return moved ? SongModel::tr("Tracks reordered")
                         : SongModel::tr("Track renamed %1").arg(QString::fromStdString(after.tracks[index].name));
        }
    if (after.sections.size() != before.sections.size())
        return after.sections.size() > before.sections.size() ? SongModel::tr("Pattern added")
                                                              : SongModel::tr("Pattern deleted");
    const auto notes_before = notes_in(before);
    const auto notes_after = notes_in(after);
    if (notes_after > notes_before) {
        const auto added = notes_after - notes_before;
        return added == 1 ? SongModel::tr("Note added") : SongModel::tr("%1 notes added").arg(added);
    }
    if (notes_after < notes_before) {
        const auto removed = notes_before - notes_after;
        return removed == 1 ? SongModel::tr("Note removed") : SongModel::tr("%1 notes removed").arg(removed);
    }
    // Before the clips: a new meter moves every clip to keep its bar.
    if (!(after.meter == before.meter)) return SongModel::tr("Meter changed");
    for (std::size_t index = 0; index < after.patterns.size() && index < before.patterns.size(); ++index)
        if (after.patterns[index].pattern.length() != before.patterns[index].pattern.length())
            return SongModel::tr("Pattern length changed");
    if (const auto clips = describe_clip_change(before, after); !clips.isEmpty()) return clips;
    if (after.audio_clips != before.audio_clips) return SongModel::tr("Audio clip edited");
    for (std::size_t index = 0; index < after.tracks.size(); ++index)
        if (const auto track = describe_track_change(before.tracks[index], after.tracks[index]); !track.isEmpty())
            return track;
    if (!(after.tempo == before.tempo)) return SongModel::tr("Tempo changed");
    if (after.master_gain_db != before.master_gain_db) return SongModel::tr("Master level changed");
    if (after.returns != before.returns) return SongModel::tr("Return tracks changed");
    if (!same_rack(before.master_inserts, after.master_inserts)) return SongModel::tr("Master effects changed");
    for (std::size_t index = 0; index < after.sections.size(); ++index) {
        const auto& was = before.sections[index];
        const auto& now = after.sections[index];
        if (now.name != was.name)
            return SongModel::tr("Pattern renamed %1").arg(QString::fromStdString(now.name));
        if (!(now == was)) return SongModel::tr("Key or meter of %1 changed").arg(QString::fromStdString(now.name));
    }
    for (std::size_t index = 0; index < after.patterns.size() && index < before.patterns.size(); ++index)
        if (after.patterns[index].pattern.swing() != before.patterns[index].pattern.swing())
            return SongModel::tr("Swing changed");
    if (!(after.tuning == before.tuning) || !(after.scale == before.scale) ||
        after.root_degree != before.root_degree || after.auto_scale != before.auto_scale)
        return SongModel::tr("Tuning or scale changed");
    if (!(after.modulators == before.modulators)) return SongModel::tr("Modulation changed");
    if (!(after.launcher == before.launcher)) return SongModel::tr("Scenes changed");
    if (!(after.midi_bindings == before.midi_bindings)) return SongModel::tr("Controller mapping changed");
    if (after.notes != before.notes) return SongModel::tr("Song notes edited");
    // What is left is a note moved, lengthened or played harder: the same
    // notes, edited.
    return SongModel::tr("Notes edited");
}
} // namespace

QVariantList SongModel::history() const {
    QVariantList list;
    if (history_.empty()) return list;
    std::set<std::uint64_t> line;
    for (auto found = history_.find(state_id_); found != history_.end();) {
        line.insert(found->first);
        if (!found->second.parent) break;
        found = history_.find(*found->second.parent);
    }
    // Depth first from the start, a step's later branches indented under it.
    std::uint64_t root = history_.begin()->first;
    for (const auto& [id, node] : history_)
        if (!node.parent) root = id;
    std::vector<std::pair<std::uint64_t, int>> pending{{root, 0}};
    while (!pending.empty()) {
        const auto [id, depth] = pending.back();
        pending.pop_back();
        const auto& node = history_.at(id);
        QString label = tr("Start");
        if (node.parent) label = stepLabel(id);
        list.push_back(QVariantMap{{"id", static_cast<qint64>(id)},
                                   {"label", label},
                                   {"time", QDateTime::fromMSecsSinceEpoch(node.made).toString("HH:mm:ss")},
                                   {"depth", depth},
                                   {"current", id == state_id_},
                                   {"onPath", line.contains(id)}});
        // The first child continues the line; later ones are branches.
        for (std::size_t index = node.children.size(); index-- > 0;)
            pending.push_back({node.children[index], depth + (index == 0 ? 0 : 1)});
    }
    return list;
}

const blokkily::Song& SongModel::songAtStep(std::uint64_t id) const {
    // The step the song is at is stored only when it is left; until then the
    // live song is that step.
    return id == state_id_ ? song_ : history_.at(id).snapshot.song;
}

QString SongModel::stepLabel(std::uint64_t id) const {
    const auto& node = history_.at(id);
    if (!node.parent) return tr("Start");
    // CLEAR takes tracks, clips and notes away at once, and reading the two
    // songs would name only the first of them.
    if (node.cleared_song) return tr("Song cleared");
    return describe_step(songAtStep(*node.parent), songAtStep(id));
}

QString SongModel::undoLabel() const { return canUndo() ? stepLabel(state_id_) : QString(); }

QString SongModel::redoLabel() const { return canRedo() ? stepLabel(*history_.at(state_id_).next) : QString(); }

void SongModel::markSaved() {
    saved_id_ = state_id_;
    versions_changed_ = false;
    last_merge_.clear();
    emit historyChanged();
}

void SongModel::markUnsaved() {
    // An id no state ever has.
    saved_id_ = next_id_++;
    emit historyChanged();
}

void SongModel::clearHistory() {
    state_id_ = next_id_++;
    resetHistory();
    last_merge_.clear();
    emit historyChanged();
}
