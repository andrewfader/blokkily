#include "pattern_model.hpp"

#include "blokkily/notation/lyrics.hpp"

#include "blokkily/model/groove.hpp"
#include "blokkily/guide/narrator.hpp"

#include <QString>
#include <QVariantMap>

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <vector>

namespace {
QString hex2(int value) {
    return QString("%1").arg(qBound(0, value, 255), 2, 16, QChar('0')).toUpper();
}

// Velocity has exactly one numeric meaning in this app: MIDI units. Computing
// it in one place keeps the tracker and the inspector from disagreeing.
int velocity_units(float velocity) {
    return qBound(0, qRound(static_cast<double>(velocity) * 127.0), 127);
}

// The pitch a step carries, said in the song's tuning. A chord is one event
// rather than a stack of notes, so it is named by its lowest voice and how many
// voices stand on it; every editor asks here so none of them can disagree.
QString pitch_label(const SongModel* song, const blokkily::Trigger& trigger) {
    if (song == nullptr) return QStringLiteral("---");
    if (const auto* note = std::get_if<blokkily::Note>(&trigger.musical_data))
        return song->pitchName(note->key, note->cents);
    const auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
    const double root_cents = chord.cents.empty() ? 0.0 : chord.cents.front();
    return QString("%1+%2").arg(song->pitchName(chord.root, root_cents))
                           .arg(chord.intervals.size() > 1 ? chord.intervals.size() - 1 : 0);
}

// The key an instrument is told for the step's lowest voice, and how many
// voices it holds.
int pitch_key(const blokkily::Trigger& trigger) {
    if (const auto* note = std::get_if<blokkily::Note>(&trigger.musical_data)) return note->key;
    return std::get<blokkily::Chord>(trigger.musical_data).root;
}

double pitch_cents(const blokkily::Trigger& trigger) {
    if (const auto* note = std::get_if<blokkily::Note>(&trigger.musical_data)) return note->cents;
    const auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
    return chord.cents.empty() ? 0.0 : chord.cents.front();
}

int pitch_voices(const blokkily::Trigger& trigger) {
    if (std::holds_alternative<blokkily::Note>(trigger.musical_data)) return 1;
    return static_cast<int>(std::get<blokkily::Chord>(trigger.musical_data).intervals.size());
}

// How hard a step is struck, as the tracker's VEL column and the inspector's
// VELOCITY dial read it: a note's velocity, a chord's own velocity, or the
// loudest voice of a chord whose voices were struck apart. Moving that one
// value moves the whole step (see scale_chord_velocity).
float step_velocity(const blokkily::Trigger& trigger) {
    if (const auto* note = std::get_if<blokkily::Note>(&trigger.musical_data))
        return note->velocity;
    const auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
    if (chord.velocities.empty()) return chord.velocity;
    return *std::max_element(chord.velocities.begin(), chord.velocities.end());
}

// Every voice's velocity, and its length in ticks, in interval order: one entry
// for a note, one per voice for a chord.
QVariantList voice_velocities(const blokkily::Trigger& trigger) {
    QVariantList values;
    if (const auto* note = std::get_if<blokkily::Note>(&trigger.musical_data)) {
        values.push_back(static_cast<double>(note->velocity));
        return values;
    }
    const auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
    for (std::size_t voice = 0; voice < chord.intervals.size(); ++voice)
        values.push_back(static_cast<double>(blokkily::voice_velocity(chord, voice)));
    return values;
}

QVariantList voice_lengths(const blokkily::Trigger& trigger) {
    QVariantList values;
    if (std::holds_alternative<blokkily::Note>(trigger.musical_data)) {
        values.push_back(static_cast<int>(trigger.duration));
        return values;
    }
    const auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
    for (std::size_t voice = 0; voice < chord.intervals.size(); ++voice)
        values.push_back(static_cast<int>(blokkily::voice_duration(chord, voice, trigger.duration)));
    return values;
}

// Sets how hard a whole chord is struck. A chord struck as one takes the new
// velocity; a chord whose voices were struck apart keeps their balance, its
// loudest voice landing on the new velocity and the others scaled with it.
void scale_chord_velocity(blokkily::Chord& chord, float velocity) {
    const float loudest = chord.velocities.empty()
                              ? chord.velocity
                              : *std::max_element(chord.velocities.begin(), chord.velocities.end());
    chord.velocity = velocity;
    for (auto& voice : chord.velocities)
        voice = loudest > 0.0F ? std::clamp(voice * velocity / loudest, 0.0F, 1.0F) : velocity;
}

QVariantList voice_keys(const blokkily::Trigger& trigger) {
    QVariantList keys;
    if (const auto* note = std::get_if<blokkily::Note>(&trigger.musical_data)) {
        keys.push_back(static_cast<int>(note->key));
        return keys;
    }
    const auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
    for (const auto interval : chord.intervals)
        keys.push_back(qBound(0, chord.root + interval, 127));
    return keys;
}

void transpose_trigger(blokkily::Trigger& trigger, int semitones) {
    if (auto* note = std::get_if<blokkily::Note>(&trigger.musical_data)) {
        note->key = static_cast<std::int16_t>(qBound(0, note->key + semitones, 127));
        return;
    }
    auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
    chord.root = static_cast<std::int16_t>(qBound(0, chord.root + semitones, 127));
}

QString lock_text(const blokkily::Trigger& trigger) {
    if (trigger.locks.empty()) return QStringLiteral("---");
    const auto& lock = trigger.locks.front();
    // Tracker-style effect column: the insert it locks (F1, F2.. for the
    // track's first, second effect, RAF1 for return A's first, MF1 for the
    // master's first; nothing for the instrument), its kind,
    // parameter index, then the value.
    return QString("%1%2%3%4")
        .arg(lock.slot < 0 ? QString()
             : lock.bus_kind == blokkily::BusKind::ret
                 ? QString("R%1F%2").arg(QChar('A' + static_cast<int>(lock.bus % 26))).arg(lock.slot + 1)
             : lock.bus_kind == blokkily::BusKind::master ? QString("MF%1").arg(lock.slot + 1)
                                                          : QString("F%1").arg(lock.slot + 1))
        .arg(lock.kind == blokkily::ParameterLock::Kind::modulation ? "M" : "A")
        .arg(lock.parameter_index, 1, 16)
        .arg(hex2(qRound(lock.value * 127.0)));
}
}

PatternModel::PatternModel(SongModel* song, QObject* parent)
    : QAbstractListModel(parent), song_(song) {
    selected_step_ = 8;
    if (song_ != nullptr)
        QObject::connect(song_, &SongModel::songChanged, this, &PatternModel::refresh);
    QObject::connect(this, &PatternModel::selectionChanged, this, &PatternModel::selectedChanged);
    // Connected first, so the count has moved before any editor reads it.
    QObject::connect(this, &PatternModel::patternChanged, this, [this] { ++revision_; });
    QObject::connect(this, &PatternModel::patternChanged, this, &PatternModel::rollRangeChanged);
}

// The editors project whichever pattern the song has open, so switching
// patterns in the arrangement moves all three views at once.
blokkily::Pattern& PatternModel::pattern() { return song_->editPattern(); }
const blokkily::Pattern& PatternModel::pattern() const { return song_->editPattern(); }

void PatternModel::emitBusEvent(blokkily::guide::EventKind kind, const std::string& label,
                                const std::string& detail) {
    if (bus_ == nullptr) return;
    bus_->publish(blokkily::guide::AppEvent{event_source_, kind, label, detail});
}

// The producer put the cursor to use: a press or a key moved it, or an edit
// was made at it. A pattern change that only keeps it in range is not this.
void PatternModel::announceCursor() {
    emit selectionChanged();
    emit cursorUsed();
}

void PatternModel::refresh() {
    // Another pattern opened: the roll fits its notes again.
    if (roll_low_ && (song_ == nullptr || song_->currentPattern() != roll_pattern_))
        roll_low_.reset();
    // A shorter pattern, or another one opened, keeps the cursor on a step
    // that exists.
    const bool clamped = selected_step_ >= stepCount();
    if (clamped) selected_step_ = stepCount() - 1;
    // A fader pulled, a pan turned: the rows read the same, so the editors
    // are left alone rather than rebuilt once per pointer move.
    if (song_ != nullptr && song_->mixOnlyChange()) return;
    // Chosen notes an undo, or another part opening, took away are let go.
    if (!selected_notes_.empty() && !moving_notes_) {
        const bool other_part = song_ == nullptr || selected_notes_part_ != song_->currentPattern();
        const auto before = selected_notes_.size();
        if (other_part) selected_notes_.clear();
        else std::erase_if(selected_notes_, [this](const auto& note) {
            return rollNoteDuration(note.first, note.second) <= 0;
        });
        if (selected_notes_.size() != before) noteSelectionMoved();
    }
    beginResetModel();
    endResetModel();
    emit patternChanged();
    // The cursor is announced only when it moved: the tracker scrolls to
    // it on every announcement, which must not undo a scroll made to read
    // rows further down.
    if (clamped) emit selectionChanged();
    // The step under the cursor may hold something else now, though the
    // cursor stayed where it was.
    else emit selectedChanged();
}

int PatternModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(pattern().events().size());
}

QVariant PatternModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) return {};
    const auto& event = pattern().events()[static_cast<std::size_t>(index.row())];
    switch (role) {
    case IdRole: return QVariant::fromValue<qulonglong>(event.id);
    case StepRole: return static_cast<int>(event.start / ticks_per_step);
    case KeyRole: return pitch_key(event);
    case NameRole: return pitch_label(song_, event);
    case DurationRole: return static_cast<int>(event.duration);
    case VelocityRole: return hex2(velocity_units(step_velocity(event)));
    case LockRole: return lock_text(event);
    case VoiceKeysRole: return voice_keys(event);
    case VoiceVelocitiesRole: return voice_velocities(event);
    case VoiceLengthsRole: return voice_lengths(event);
    default: return {};
    }
}

QHash<int, QByteArray> PatternModel::roleNames() const {
    return {{IdRole, "eventId"}, {StepRole, "step"}, {KeyRole, "key"},
            {NameRole, "noteName"}, {DurationRole, "duration"},
            {VelocityRole, "velocityHex"}, {LockRole, "lockText"},
            {VoiceKeysRole, "voiceKeys"}, {VoiceVelocitiesRole, "voiceVelocities"},
            {VoiceLengthsRole, "voiceLengths"}};
}

const blokkily::Trigger* PatternModel::triggerAt(int step) const {
    for (const auto& event : pattern().events())
        if (event.start / ticks_per_step == step) return &event;
    return nullptr;
}

// One row projection feeding both the step grid and the tracker, so the two
// editors can never disagree about what a step contains.
QVariantList PatternModel::controls() const {
    QVariantList rows;
    for (const auto& control : pattern().continuous()) {
        QVariantMap row;
        row["tick"] = static_cast<qint64>(control.tick);
        row["controller"] = static_cast<int>(control.controller);
        switch (control.kind) {
        case blokkily::ContinuousEvent::Kind::pitch_bend:
            row["kind"] = QStringLiteral("bend");
            row["level"] = (static_cast<double>(control.value) - 8192.0) / 8192.0;
            break;
        case blokkily::ContinuousEvent::Kind::control_change:
            row["kind"] = QStringLiteral("cc");
            row["level"] = static_cast<double>(control.value) / 127.0;
            break;
        case blokkily::ContinuousEvent::Kind::channel_pressure:
            row["kind"] = QStringLiteral("pressure");
            row["level"] = static_cast<double>(control.value) / 127.0;
            break;
        case blokkily::ContinuousEvent::Kind::poly_pressure:
            row["kind"] = QStringLiteral("poly");
            row["level"] = static_cast<double>(control.value) / 127.0;
            break;
        }
        rows.push_back(row);
    }
    return rows;
}

int PatternModel::patternTicks() const { return static_cast<int>(pattern().length()); }

namespace {
struct Lane {
    blokkily::ContinuousEvent::Kind kind;
    std::uint8_t controller;
};
std::optional<Lane> lane_of(const QString& kind, int controller) {
    using Kind = blokkily::ContinuousEvent::Kind;
    if (kind == QStringLiteral("bend")) return Lane{Kind::pitch_bend, 0};
    if (kind == QStringLiteral("pressure")) return Lane{Kind::channel_pressure, 0};
    // Poly pressure: one key's own pressure, the key as the controller.
    if (kind == QStringLiteral("poly") && controller >= 0 && controller < 128)
        return Lane{Kind::poly_pressure, static_cast<std::uint8_t>(controller)};
    if (kind == QStringLiteral("cc") && controller >= 0 && controller < 120 && controller != 64)
        return Lane{Kind::control_change, static_cast<std::uint8_t>(controller)};
    return std::nullopt;
}
std::uint16_t lane_value(const Lane& lane, double level) {
    if (!std::isfinite(level)) level = 0.0;
    if (lane.kind == blokkily::ContinuousEvent::Kind::pitch_bend)
        return static_cast<std::uint16_t>(
            std::clamp<long>(std::lround(8192.0 + std::clamp(level, -1.0, 1.0) * 8192.0), 0, 16383));
    return static_cast<std::uint16_t>(std::lround(std::clamp(level, 0.0, 1.0) * 127.0));
}
} // namespace

// --- Per-note expression lanes ----------------------------------------------

namespace {
// The note lanes: the selected note's own pitch, timbre and pressure.
std::optional<blokkily::NoteExpression::Kind> note_lane_of(const QString& kind) {
    using Kind = blokkily::NoteExpression::Kind;
    if (kind == QStringLiteral("notepitch")) return Kind::pitch;
    if (kind == QStringLiteral("notetimbre")) return Kind::timbre;
    if (kind == QStringLiteral("notepressure")) return Kind::pressure;
    return std::nullopt;
}
// The lane shows pitch from -12 to +12 semitones; timbre and pressure 0..1.
constexpr double note_pitch_span = 12.0;
float note_value(blokkily::NoteExpression::Kind kind, double level) {
    if (!std::isfinite(level)) level = 0.0;
    if (kind == blokkily::NoteExpression::Kind::pitch)
        return static_cast<float>(std::clamp(level, -1.0, 1.0) * note_pitch_span);
    return static_cast<float>(std::clamp(level, 0.0, 1.0));
}
void sort_expression(std::vector<blokkily::NoteExpression>& points) {
    std::stable_sort(points.begin(), points.end(), [](const auto& a, const auto& b) {
        return a.voice != b.voice ? a.voice < b.voice : a.offset < b.offset;
    });
}
} // namespace

QVariantList PatternModel::noteExpression() const {
    QVariantList rows;
    const auto* trigger = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
    if (trigger == nullptr) return rows;
    for (const auto& point : trigger->expression) {
        QVariantMap row;
        row["tick"] = static_cast<qint64>(trigger->start + point.offset);
        row["offset"] = static_cast<qint64>(point.offset);
        row["voice"] = point.voice;
        switch (point.kind) {
        case blokkily::NoteExpression::Kind::pitch:
            row["kind"] = QStringLiteral("notepitch");
            row["level"] = std::clamp(point.value / note_pitch_span, -1.0, 1.0);
            break;
        case blokkily::NoteExpression::Kind::timbre:
            row["kind"] = QStringLiteral("notetimbre");
            row["level"] = static_cast<double>(point.value);
            break;
        case blokkily::NoteExpression::Kind::pressure:
            row["kind"] = QStringLiteral("notepressure");
            row["level"] = static_cast<double>(point.value);
            break;
        }
        row["value"] = static_cast<double>(point.value);
        rows.push_back(row);
    }
    return rows;
}

bool PatternModel::editNoteExpression(const QString& kind, int voice, int fromTick, int toTick,
                                      const std::function<void(std::vector<blokkily::NoteExpression>&,
                                                               blokkily::NoteExpression::Kind,
                                                               blokkily::Tick, blokkily::Tick)>& edit) {
    const auto dimension = note_lane_of(kind);
    const auto* trigger = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
    if (!dimension || trigger == nullptr || voice < 0 || voice > 255) return false;
    // Offsets into the note, which the lane shows from the note's start.
    const auto last = std::max<blokkily::Tick>(0, trigger->duration - 1);
    const auto from = std::clamp<blokkily::Tick>(std::min(fromTick, toTick) - trigger->start, 0, last);
    const auto to = std::clamp<blokkily::Tick>(std::max(fromTick, toTick) - trigger->start, 0, last);
    if (std::max(fromTick, toTick) < trigger->start) return false;
    mutate(selected_step_, [&](blokkily::Trigger& edited) {
        edit(edited.expression, *dimension, from, to);
        sort_expression(edited.expression);
    });
    return true;
}

void PatternModel::drawControl(const QString& kind, int controller, int fromTick,
                               double fromLevel, int toTick, double toLevel) {
    if (note_lane_of(kind)) {
        const auto* trigger = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
        if (trigger == nullptr) return;
        const auto start = trigger->start;
        const bool reversed = fromTick > toTick;
        const double low_level = reversed ? toLevel : fromLevel;
        const double high_level = reversed ? fromLevel : toLevel;
        (void)editNoteExpression(kind, controller, fromTick, toTick,
            [&](auto& points, auto dimension, blokkily::Tick from, blokkily::Tick to) {
                std::erase_if(points, [&](const blokkily::NoteExpression& point) {
                    return point.voice == controller && point.kind == dimension &&
                           point.offset >= from && point.offset <= to;
                });
                constexpr blokkily::Tick grid = 15;
                const auto span = std::max<blokkily::Tick>(1, to - from);
                for (blokkily::Tick offset = from;;) {
                    const double along = to == from ? 1.0 : static_cast<double>(offset - from) / span;
                    points.push_back({static_cast<std::uint8_t>(controller), offset, dimension,
                                      note_value(dimension, low_level + (high_level - low_level) * along)});
                    if (offset == to) break;
                    offset = std::min(to, (offset / grid + 1) * grid);
                }
                (void)start;
            });
        return;
    }
    const auto lane = lane_of(kind, controller);
    if (!lane) return;
    const auto last = pattern().length() - 1;
    auto from = std::clamp<blokkily::Tick>(fromTick, 0, last);
    auto to = std::clamp<blokkily::Tick>(toTick, 0, last);
    if (from > to) {
        std::swap(from, to);
        std::swap(fromLevel, toLevel);
    }
    song_->checkpoint();
    auto& edited = pattern();
    (void)edited.erase_continuous(lane->kind, lane->controller, from, to + 1);
    constexpr blokkily::Tick grid = 15;
    for (blokkily::Tick tick = from;;) {
        const double along = to == from ? 1.0 : static_cast<double>(tick - from) /
                                                     static_cast<double>(to - from);
        edited.add_continuous({tick, lane->kind, lane->controller,
                               lane_value(*lane, fromLevel + (toLevel - fromLevel) * along)});
        if (tick == to) break;
        tick = std::min(to, (tick / grid + 1) * grid);
    }
    emit patternChanged();
    emit contentChanged();
}

bool PatternModel::moveControl(const QString& kind, int controller, int fromTick, int toTick,
                               double level) {
    if (note_lane_of(kind)) {
        const auto* trigger = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
        if (trigger == nullptr) return false;
        const auto dimension = *note_lane_of(kind);
        const auto offset = fromTick - trigger->start;
        const bool found = std::any_of(trigger->expression.begin(), trigger->expression.end(),
            [&](const auto& point) {
                return point.voice == controller && point.kind == dimension && point.offset == offset;
            });
        if (!found) return false;
        const auto last = std::max<blokkily::Tick>(0, trigger->duration - 1);
        const auto target = std::clamp<blokkily::Tick>(toTick - trigger->start, 0, last);
        mutate(selected_step_, [&](blokkily::Trigger& edited) {
            std::erase_if(edited.expression, [&](const auto& point) {
                return point.voice == controller && point.kind == dimension &&
                       (point.offset == offset || point.offset == target);
            });
            edited.expression.push_back({static_cast<std::uint8_t>(controller), target, dimension,
                                         note_value(dimension, level)});
            sort_expression(edited.expression);
        });
        return true;
    }
    const auto lane = lane_of(kind, controller);
    if (!lane) return false;
    const auto held = pattern().continuous();
    const bool found = std::any_of(held.begin(), held.end(), [&](const auto& event) {
        return event.tick == fromTick && event.kind == lane->kind &&
               event.controller == lane->controller;
    });
    if (!found) return false;
    const auto to = std::clamp<blokkily::Tick>(toTick, 0, pattern().length() - 1);
    song_->checkpoint();
    auto& edited = pattern();
    (void)edited.erase_continuous(lane->kind, lane->controller, fromTick, fromTick + 1);
    edited.add_continuous({to, lane->kind, lane->controller, lane_value(*lane, level)});
    emit patternChanged();
    emit contentChanged();
    return true;
}

int PatternModel::eraseControls(const QString& kind, int controller, int fromTick, int toTick) {
    if (note_lane_of(kind)) {
        const auto* trigger = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
        if (trigger == nullptr) return 0;
        const auto dimension = *note_lane_of(kind);
        const auto from = std::min(fromTick, toTick) - trigger->start;
        const auto to = std::max(fromTick, toTick) - trigger->start;
        const auto doomed = std::count_if(trigger->expression.begin(), trigger->expression.end(),
            [&](const auto& point) {
                return point.voice == controller && point.kind == dimension && point.offset >= from &&
                       point.offset <= to;
            });
        if (doomed == 0) return 0;
        mutate(selected_step_, [&](blokkily::Trigger& edited) {
            std::erase_if(edited.expression, [&](const auto& point) {
                return point.voice == controller && point.kind == dimension && point.offset >= from &&
                       point.offset <= to;
            });
        });
        return static_cast<int>(doomed);
    }
    const auto lane = lane_of(kind, controller);
    if (!lane) return 0;
    const auto from = std::min(fromTick, toTick);
    const auto to = std::max(fromTick, toTick);
    const auto held = pattern().continuous();
    const auto doomed = std::count_if(held.begin(), held.end(), [&](const auto& event) {
        return event.kind == lane->kind && event.controller == lane->controller &&
               event.tick >= from && event.tick <= to;
    });
    if (doomed == 0) return 0;
    song_->checkpoint();
    const auto erased = pattern().erase_continuous(lane->kind, lane->controller, from, to + 1);
    emit patternChanged();
    emit contentChanged();
    return static_cast<int>(erased);
}

QVariantList PatternModel::stemRows() const {
    QVariantList rows;
    if (song_ == nullptr) return rows;
    const auto& song = song_->song();
    const int steps = stepCount();
    for (int track = 0; track < song_->trackCount(); ++track) {
        QVariantList on;
        for (int step = 0; step < steps; ++step) on.push_back(false);
        const int part = song_->partOf(song_->currentSection(), track);
        if (part >= 0)
            for (const auto& trigger : song.patterns[static_cast<std::size_t>(part)].pattern.events()) {
                const auto step = static_cast<int>(trigger.start / ticks_per_step);
                if (step >= 0 && step < steps) on[step] = true;
            }
        QVariantMap row;
        row["track"] = track;
        row["name"] = QString::fromStdString(song.tracks[static_cast<std::size_t>(track)].name);
        row["selected"] = track == song_->selectedTrack();
        row["steps"] = on;
        rows.push_back(row);
    }
    return rows;
}

namespace {
// One tracker row: a step of a channel, or an empty one.
QVariantMap tracker_row(const SongModel* song, const blokkily::Trigger* trigger) {
    QVariantMap row;
    row["active"] = trigger != nullptr;
    row["noteName"] = trigger != nullptr ? pitch_label(song, *trigger) : QStringLiteral("---");
    row["velocityHex"] = trigger != nullptr ? hex2(velocity_units(step_velocity(*trigger)))
                                            : QStringLiteral("--");
    row["lockText"] = trigger != nullptr ? lock_text(*trigger) : QStringLiteral("---");
    row["hasLock"] = trigger != nullptr && !trigger->locks.empty();
    return row;
}

// The first note on `step` of track `track`'s part of the open section.
const blokkily::Trigger* part_trigger(const SongModel* song, int track, int step) {
    if (song == nullptr || track < 0 || track >= song->trackCount()) return nullptr;
    const int part = song->partOf(song->currentSection(), track);
    if (part < 0) return nullptr;
    for (const auto& trigger :
         song->song().patterns[static_cast<std::size_t>(part)].pattern.events())
        if (trigger.start / PatternModel::ticks_per_step == step) return &trigger;
    return nullptr;
}
} // namespace

QVariantMap PatternModel::trackerCell(int track, int step) const {
    if (step < 0 || step >= stepCount()) return tracker_row(song_, nullptr);
    return tracker_row(song_, part_trigger(song_, track, step));
}

bool PatternModel::stemStep(int track, int step) const {
    return step >= 0 && step < stepCount() && part_trigger(song_, track, step) != nullptr;
}

QVariantList PatternModel::trackerHeads() const {
    QVariantList heads;
    if (song_ == nullptr) return heads;
    const auto& song = song_->song();
    for (int track = 0; track < song_->trackCount(); ++track) {
        QVariantMap head;
        head["track"] = track;
        head["name"] = QString::fromStdString(song.tracks[static_cast<std::size_t>(track)].name);
        head["selected"] = track == song_->selectedTrack();
        head["hasPart"] = song_->partOf(song_->currentSection(), track) >= 0;
        heads.push_back(head);
    }
    return heads;
}

QVariantList PatternModel::trackerChannels() const {
    QVariantList channels;
    if (song_ == nullptr) return channels;
    const auto& song = song_->song();
    const int steps = stepCount();
    for (int track = 0; track < song_->trackCount(); ++track) {
        // Empty rows first, then the part's notes written over them.
        std::vector<const blokkily::Trigger*> at(static_cast<std::size_t>(steps), nullptr);
        const int part = song_->partOf(song_->currentSection(), track);
        if (part >= 0)
            for (const auto& trigger :
                 song.patterns[static_cast<std::size_t>(part)].pattern.events()) {
                const auto step = static_cast<int>(trigger.start / ticks_per_step);
                if (step >= 0 && step < steps && at[static_cast<std::size_t>(step)] == nullptr)
                    at[static_cast<std::size_t>(step)] = &trigger;
            }
        QVariantList rows;
        rows.reserve(steps);
        for (const auto* trigger : at) rows.push_back(tracker_row(song_, trigger));
        QVariantMap channel;
        channel["track"] = track;
        channel["name"] =
            QString::fromStdString(song.tracks[static_cast<std::size_t>(track)].name);
        channel["selected"] = track == song_->selectedTrack();
        channel["hasPart"] = part >= 0;
        channel["rows"] = rows;
        channels.push_back(channel);
    }
    return channels;
}

void PatternModel::selectChannelStep(int track, int step) {
    if (song_ == nullptr || track < 0 || track >= song_->trackCount()) return;
    if (track != song_->selectedTrack()) song_->selectTrack(track);
    selectStep(step);
}

void PatternModel::toggleStemStep(int track, int step, int key) {
    (void)setStemStep(track, step, !stemStep(track, step), key);
}

bool PatternModel::setStemStep(int track, int step, bool on, int key) {
    if (song_ == nullptr || track < 0 || track >= song_->trackCount()) return false;
    if (stemStep(track, step) == on) return false;
    song_->selectTrack(track);
    return setStep(step, on, key);
}

QVariantList PatternModel::steps() const {
    QVariantList rows;
    const int count = stepCount();
    rows.reserve(count);
    for (int step = 0; step < count; ++step) rows.push_back(stepRow(step));
    return rows;
}

QVariantMap PatternModel::stepRow(int step) const {
    QVariantMap row;
    const auto* trigger = step < 0 || step >= stepCount() ? nullptr : triggerAt(step);
    row["active"] = trigger != nullptr;
    row["selected"] = step == selected_step_;
    if (trigger == nullptr) {
        row["noteName"] = "---";
        row["velocityHex"] = "--";
        row["lockText"] = "---";
        row["velocity"] = 0.0;
        row["velocityUnits"] = 0;
        row["hasLock"] = false;
        row["key"] = 0;
        row["cents"] = 0.0;
        row["voices"] = 0;
        row["ratchets"] = 0;
        row["duration"] = 0;
        row["voiceKeys"] = QVariantList{};
        row["voiceVelocities"] = QVariantList{};
        row["voiceLengths"] = QVariantList{};
    } else {
        const float velocity = step_velocity(*trigger);
        row["noteName"] = pitch_label(song_, *trigger);
        row["velocityHex"] = hex2(velocity_units(velocity));
        row["velocityUnits"] = velocity_units(velocity);
        row["lockText"] = lock_text(*trigger);
        row["velocity"] = static_cast<double>(velocity);
        row["hasLock"] = !trigger->locks.empty();
        row["key"] = pitch_key(*trigger);
        row["cents"] = pitch_cents(*trigger);
        row["voices"] = pitch_voices(*trigger);
        row["ratchets"] = static_cast<int>(trigger->ratchets);
        row["duration"] = static_cast<int>(trigger->duration);
        row["voiceKeys"] = voice_keys(*trigger);
        row["voiceVelocities"] = voice_velocities(*trigger);
        row["voiceLengths"] = voice_lengths(*trigger);
    }
    return row;
}

QVariantMap PatternModel::selected() const {
    QVariantMap detail;
    const auto* trigger = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
    detail["step"] = selected_step_;
    detail["exists"] = trigger != nullptr;
    if (trigger == nullptr) return detail;
    detail["key"] = pitch_key(*trigger);
    detail["noteName"] = pitch_label(song_, *trigger);
    detail["cents"] = pitch_cents(*trigger);
    detail["voices"] = pitch_voices(*trigger);
    detail["velocity"] = static_cast<double>(step_velocity(*trigger));
    detail["velocityUnits"] = velocity_units(step_velocity(*trigger));
    // Each voice of a chord, for the inspector's per-voice velocity bars: its
    // name in the song's tuning, how hard it is struck and how long it lasts.
    detail["voiceVelocities"] = voice_velocities(*trigger);
    detail["voiceLengths"] = voice_lengths(*trigger);
    QVariantList voice_units;
    for (const auto& velocity : voice_velocities(*trigger))
        voice_units.push_back(velocity_units(static_cast<float>(velocity.toDouble())));
    detail["voiceUnits"] = voice_units;
    QVariantList voice_names;
    if (song_ != nullptr)
        for (const auto& pitch : pitchesAt(selected_step_))
            voice_names.push_back(song_->pitchName(pitch.key, pitch.cents));
    detail["voiceNames"] = voice_names;
    detail["probability"] = static_cast<double>(trigger->probability);
    detail["ratchets"] = static_cast<int>(trigger->ratchets);
    detail["micro"] = static_cast<int>(trigger->micro_offset);
    const auto* chord = std::get_if<blokkily::Chord>(&trigger->musical_data);
    detail["strum"] = chord != nullptr ? static_cast<int>(chord->strum) : 0;
    detail["duration"] = static_cast<int>(trigger->duration);
    detail["loop"] = static_cast<int>(trigger->play_on_loop);
    detail["hasLock"] = !trigger->locks.empty();
    detail["lockText"] = lock_text(*trigger);
    if (!trigger->locks.empty()) {
        const auto& lock = trigger->locks.front();
        detail["lockIndex"] = lock.parameter_index;
        detail["lockValue"] = lock.value;
        detail["lockModulation"] = lock.kind == blokkily::ParameterLock::Kind::modulation;
        detail["lockSlot"] = lock.slot;
        detail["lockKind"] = lock.bus_kind == blokkily::BusKind::ret      ? QStringLiteral("return")
                             : lock.bus_kind == blokkily::BusKind::master ? QStringLiteral("master")
                                                                          : QStringLiteral("track");
        detail["lockBus"] = static_cast<int>(lock.bus);
        detail["lockName"] = QString::fromStdString(lock.parameter_id);
    } else {
        detail["lockSlot"] = -1;
        detail["lockKind"] = QStringLiteral("track");
        detail["lockBus"] = 0;
        detail["lockName"] = QString();
        detail["lockIndex"] = 0;
        detail["lockValue"] = 0.5;
        detail["lockModulation"] = false;
    }
    return detail;
}

// The roll shows at least two octaves and always widens to fit the pattern, so
// no note can be drawn outside the lanes the keyboard gutter labels.
namespace {
constexpr int minimum_roll_span = 24; // never show less than two octaves
}

namespace {
// The lowest and highest key any voice of the pattern sounds. A chord is one
// event, but each of its voices is drawn on its own lane.
std::pair<int, int> key_range(const blokkily::Pattern& pattern) {
    int lowest = 127;
    int highest = 0;
    for (const auto& event : pattern.events()) {
        if (const auto* note = std::get_if<blokkily::Note>(&event.musical_data)) {
            lowest = std::min(lowest, static_cast<int>(note->key));
            highest = std::max(highest, static_cast<int>(note->key));
            continue;
        }
        const auto& chord = std::get<blokkily::Chord>(event.musical_data);
        for (const auto interval : chord.intervals) {
            const int key = qBound(0, chord.root + interval, 127);
            lowest = std::min(lowest, key);
            highest = std::max(highest, key);
        }
    }
    if (lowest > highest) return {48, 60};
    return {lowest, highest};
}
} // namespace

std::pair<int, int> PatternModel::cachedKeyRange() const {
    if (!key_range_cache_ || key_range_cache_->first != revision_)
        key_range_cache_ = std::make_pair(revision_, key_range(pattern()));
    return key_range_cache_->second;
}

int PatternModel::lowKey() const {
    if (roll_low_) return *roll_low_;
    const auto [lowest, highest] = cachedKeyRange();
    int low = lowest - 4;
    const int span = (highest + 4) - low;
    if (span < minimum_roll_span) low -= (minimum_roll_span - span) / 2;
    return qBound(0, low, 127 - minimum_roll_span);
}

int PatternModel::highKey() const {
    if (roll_low_) return *roll_low_ + roll_span_;
    const auto highest = cachedKeyRange().second;
    return qBound(lowKey() + minimum_roll_span, highest + 4, 127);
}

void PatternModel::scrollRoll(int semitones) {
    const int low = lowKey();
    const int span = highKey() - low;
    const int moved = qBound(0, low + semitones, 127 - span);
    roll_span_ = span;
    roll_pattern_ = song_ != nullptr ? song_->currentPattern() : -1;
    if (roll_low_ && *roll_low_ == moved) return;
    roll_low_ = moved;
    emit rollRangeChanged(); // the view moved; the pattern did not
}

void PatternModel::zoomRoll(int semitones) {
    const int low = lowKey();
    const int high = highKey();
    const int span = qBound(12, high - low + semitones, 127);
    const int middle = (low + high) / 2;
    const int moved = qBound(0, middle - span / 2, 127 - span);
    roll_pattern_ = song_ != nullptr ? song_->currentPattern() : -1;
    if (roll_low_ && *roll_low_ == moved && roll_span_ == span) return;
    roll_low_ = moved;
    roll_span_ = span;
    emit rollRangeChanged(); // the view moved; the pattern did not
}

QVariantList PatternModel::noteVelocities() const {
    QVariantList notes;
    for (int row = 0; row < rowCount(); ++row) {
        const auto at = index(row);
        double loudest = 0.0;
        for (const auto& voice : data(at, VoiceVelocitiesRole).toList()) loudest = std::max(loudest, voice.toDouble());
        const int step = data(at, StepRole).toInt();
        notes.push_back(QVariantMap{{"step", step}, {"tick", step * static_cast<int>(ticks_per_step)},
                                    {"level", loudest}});
    }
    return notes;
}

int PatternModel::stepCount() const {
    const auto length = pattern().length();
    return std::max(1, static_cast<int>((length + ticks_per_step - 1) / ticks_per_step));
}

bool PatternModel::hasStep(int step) const { return triggerAt(step) != nullptr; }

int PatternModel::stepDuration(int step) const {
    const auto* trigger = triggerAt(step);
    return trigger == nullptr ? 0 : static_cast<int>(trigger->duration);
}

int PatternModel::stepKey(int step) const {
    const auto* trigger = triggerAt(step);
    return trigger == nullptr ? 0 : pitch_key(*trigger);
}

void PatternModel::selectStep(int step) {
    // Selection is not an edit: the arrangement still plays what it played, so
    // nothing here may reach the engine and interrupt it.
    selected_step_ = qBound(-1, step, stepCount() - 1);
    // The cursor gone to a step none of the chosen notes is on lets them go,
    // so a key meant for that step never edits notes chosen earlier.
    if (!selected_notes_.empty() && !moving_notes_ &&
        std::none_of(selected_notes_.begin(), selected_notes_.end(),
                     [this](const auto& note) { return note.first == selected_step_; })) {
        selected_notes_.clear();
        noteSelectionMoved();
    }
    announceCursor();
}

void PatternModel::toggleStep(int step, int key) { (void)setStep(step, !hasStep(step), key); }

bool PatternModel::setStep(int step, bool on, int key) {
    if (step < 0 || step >= stepCount() || hasStep(step) == on) return false;
    song_->checkpoint();
    beginResetModel();
    if (on) {
        blokkily::Trigger trigger;
        trigger.start = step * ticks_per_step;
        trigger.duration = 96;
        trigger.musical_data = blokkily::Note{static_cast<std::int16_t>(key), 0.9F, 0.0F};
        (void)pattern().add(trigger);
    } else {
        (void)pattern().remove(triggerAt(step)->id);
    }
    endResetModel();
    selected_step_ = step;
    emit patternChanged();
    emit contentChanged();
    announceCursor();
    if (on)
        emitBusEvent(blokkily::guide::EventKind::note_added,
                     blokkily::guide::Narrator::note_name(key) + " at step " +
                         std::to_string(step + 1));
    else
        emitBusEvent(blokkily::guide::EventKind::note_removed, "step " + std::to_string(step + 1));
    return true;
}

// Writing a pitch onto a step is the same edit whichever editor asks for it,
// so the tracker's note column and the piano roll's lanes both come through
// here rather than each growing an editing path of its own.
void PatternModel::setStepKey(int step, int key) {
    if (step < 0 || step >= stepCount()) return;
    const int bounded = qBound(0, key, 127);
    // A pitch written in the roll or the tracker is a twelve-tone key, which in
    // a tuning that is not twelve-tone still means the key the instrument is
    // told. The retune the step already carried is kept, so re-pitching a
    // microtonal step does not quietly straighten it back onto equal semitones.
    const auto* existing = triggerAt(step);
    const double cents = existing == nullptr ? 0.0 : pitch_cents(*existing);
    const float velocity = existing == nullptr ? 0.9F : step_velocity(*existing);
    placeNote(step, blokkily::Note{static_cast<std::int16_t>(bounded), velocity, 0.0F, cents});
}

namespace {
int roll_voice(const blokkily::Trigger& trigger, int key) {
    const auto keys = voice_keys(trigger);
    for (int i = 0; i < keys.size(); ++i)
        if (keys[i].toInt() == key) return i;
    return -1;
}

// Materialize optional per-voice values before editing one voice so changing
// the trigger's length cannot change any of its neighbours' lengths.
blokkily::Chord& roll_chord(blokkily::Trigger& trigger) {
    if (const auto* note = std::get_if<blokkily::Note>(&trigger.musical_data)) {
        blokkily::Chord chord;
        chord.root = note->key;
        chord.intervals = {0};
        chord.velocity = note->velocity;
        chord.cents = {note->cents};
        trigger.musical_data = std::move(chord);
    }
    auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
    chord.velocities.resize(chord.intervals.size(), chord.velocity);
    chord.durations.resize(chord.intervals.size(), trigger.duration);
    chord.cents.resize(chord.intervals.size(), 0.0);
    return chord;
}

void append_roll_voice(blokkily::Trigger& target, const blokkily::Trigger& source) {
    const auto note = std::get<blokkily::Note>(source.musical_data);
    auto& chord = roll_chord(target);
    const auto voice = chord.intervals.size();
    chord.intervals.push_back(static_cast<std::int16_t>(note.key - chord.root));
    chord.cents.push_back(note.cents);
    chord.velocities.push_back(note.velocity);
    chord.durations.push_back(source.duration);
    target.duration = *std::max_element(chord.durations.begin(), chord.durations.end());
    for (auto expression : source.expression) {
        expression.voice = voice;
        target.expression.push_back(expression);
    }
}

void rebase_roll_chord(blokkily::Chord& chord) {
    const auto shift = chord.intervals.front();
    chord.root = static_cast<std::int16_t>(chord.root + shift);
    for (auto& interval : chord.intervals) interval -= shift;
}

// False means the last voice was removed and the trigger must be removed too.
bool remove_roll_voice(blokkily::Trigger& trigger, int voice) {
    if (pitch_voices(trigger) == 1) return false;
    auto& chord = roll_chord(trigger);
    chord.intervals.erase(chord.intervals.begin() + voice);
    chord.cents.erase(chord.cents.begin() + voice);
    chord.velocities.erase(chord.velocities.begin() + voice);
    chord.durations.erase(chord.durations.begin() + voice);
    rebase_roll_chord(chord);
    std::erase_if(trigger.expression, [voice](const auto& e) {
        return e.voice == static_cast<std::size_t>(voice);
    });
    for (auto& e : trigger.expression)
        if (e.voice > static_cast<std::size_t>(voice)) --e.voice;
    trigger.duration = *std::max_element(chord.durations.begin(), chord.durations.end());
    if (chord.intervals.size() == 1)
        trigger.musical_data = blokkily::Note{chord.root, chord.velocities.front(),
                                             0.0F, chord.cents.front()};
    return true;
}

// Turns a chord through `turns` inversions in the pattern itself, so every
// editor shows the voices that sound: each turn up lifts the lowest voice an
// octave, each turn down drops the highest one. An inversion the chord was
// given whole (by the assistant or a file) is folded into its voices first,
// the way the scheduler plays it. The voices keep their own velocity, length,
// tuning and expression and end in pitch order, so a strum runs from the
// lowest voice up. False, and nothing changed, when a voice would leave the
// keyboard.
bool invert_chord(blokkily::Trigger& trigger, int turns) {
    auto* chord = std::get_if<blokkily::Chord>(&trigger.musical_data);
    if (chord == nullptr || chord->intervals.size() < 2 || turns == 0) return false;
    struct Voice {
        int interval;
        double cents;
        float velocity;
        blokkily::Tick duration;
        std::size_t source;   // the voice it was, for its expression
    };
    const auto size = static_cast<int>(chord->intervals.size());
    std::vector<Voice> voices;
    for (int voice = 0; voice < size; ++voice) {
        const auto turned = voice + chord->inversion;
        const auto source = ((turned % size) + size) % size;
        const auto at = static_cast<std::size_t>(source);
        voices.push_back({chord->intervals[at] + 12 * ((turned - source) / size),
                          at < chord->cents.size() ? chord->cents[at] : 0.0,
                          blokkily::voice_velocity(*chord, at),
                          blokkily::voice_duration(*chord, at, trigger.duration),
                          static_cast<std::size_t>(voice)});
    }
    const auto pitch = [](const Voice& voice) { return voice.interval + voice.cents / 100.0; };
    for (int turn = 0; turn < std::abs(turns); ++turn) {
        const auto moved = turns > 0
            ? std::min_element(voices.begin(), voices.end(),
                  [&](const Voice& a, const Voice& b) { return pitch(a) < pitch(b); })
            : std::max_element(voices.begin(), voices.end(),
                  [&](const Voice& a, const Voice& b) { return pitch(a) < pitch(b); });
        moved->interval += turns > 0 ? 12 : -12;
    }
    std::stable_sort(voices.begin(), voices.end(),
                     [&](const Voice& a, const Voice& b) { return pitch(a) < pitch(b); });
    for (const auto& voice : voices)
        if (chord->root + voice.interval < 0 || chord->root + voice.interval > 127) return false;

    const bool own_cents = !chord->cents.empty();
    const bool own_velocities = !chord->velocities.empty();
    const bool own_durations = !chord->durations.empty();
    std::vector<std::size_t> placed(voices.size());
    chord->intervals.clear();
    chord->cents.clear();
    chord->velocities.clear();
    chord->durations.clear();
    for (std::size_t index = 0; index < voices.size(); ++index) {
        const auto& voice = voices[index];
        placed[voice.source] = index;
        chord->intervals.push_back(static_cast<std::int16_t>(voice.interval));
        if (own_cents) chord->cents.push_back(voice.cents);
        if (own_velocities) chord->velocities.push_back(voice.velocity);
        if (own_durations) chord->durations.push_back(voice.duration);
    }
    chord->inversion = 0;
    for (auto& expression : trigger.expression)
        if (expression.voice < placed.size())
            expression.voice = static_cast<std::uint8_t>(placed[expression.voice]);
    rebase_roll_chord(*chord);
    return true;
}
}

int PatternModel::rollNoteDuration(int step, int key) const {
    const auto* trigger = triggerAt(step);
    if (!trigger) return 0;
    const int voice = roll_voice(*trigger, key);
    return voice < 0 ? 0 : voice_lengths(*trigger)[voice].toInt();
}

void PatternModel::addRollNote(int step, int key) {
    if (step < 0 || step >= stepCount() || key < 0 || key > 127) return;
    if (rollNoteDuration(step, key) > 0) { selectStep(step); return; }
    if (!hasStep(step)) { setStepKey(step, key); return; }
    blokkily::Trigger added;
    added.duration = 96;
    added.musical_data = blokkily::Note{static_cast<std::int16_t>(key), 0.9F};
    mutate(step, [&added](auto& trigger) { append_roll_voice(trigger, added); });
    selectStep(step);
}

void PatternModel::eraseRollNote(int step, int key) {
    const auto* existing = triggerAt(step);
    if (!existing) return;
    const int voice = roll_voice(*existing, key);
    if (voice < 0) return;
    if (pitch_voices(*existing) == 1) { clearStep(step); return; }
    mutate(step, [voice](auto& trigger) { (void)remove_roll_voice(trigger, voice); });
    selectStep(step);
}

void PatternModel::resizeRollNote(int step, int key, int ticks) {
    const int duration = rollNoteDuration(step, key);
    const int bounded = qBound(24, ticks, 1920);
    if (duration == 0 || duration == bounded) return;
    mutate(step, [key, bounded](auto& trigger) {
        const int voice = roll_voice(trigger, key);
        if (std::holds_alternative<blokkily::Note>(trigger.musical_data)) {
            trigger.duration = bounded;
        } else {
            auto& chord = roll_chord(trigger);
            chord.durations[voice] = bounded;
            trigger.duration = *std::max_element(chord.durations.begin(), chord.durations.end());
        }
    });
}

bool PatternModel::moveRollNote(int from, int key, int to, int newKey) {
    if (to < 0 || to >= stepCount() || newKey < 0 || newKey > 127) return false;
    const auto* existing = triggerAt(from);
    if (!existing) return false;
    const int voice = roll_voice(*existing, key);
    if (voice < 0) return false;
    if (from == to && key == newKey) return true;
    // A collision must not silently destroy either of two identical pitches.
    if (rollNoteDuration(to, newKey) > 0) return false;
    auto source = *existing;
    auto moved = source;
    blokkily::Note note;
    if (const auto* single = std::get_if<blokkily::Note>(&source.musical_data)) note = *single;
    else {
        const auto& chord = std::get<blokkily::Chord>(source.musical_data);
        note.velocity = blokkily::voice_velocity(chord, voice);
        note.cents = voice < static_cast<int>(chord.cents.size()) ? chord.cents[voice] : 0.0;
    }
    note.key = static_cast<std::int16_t>(newKey);
    moved.musical_data = note;
    moved.duration = rollNoteDuration(from, key);
    moved.start = to * ticks_per_step;
    std::erase_if(moved.expression, [voice](const auto& e) {
        return e.voice != static_cast<std::size_t>(voice);
    });
    for (auto& e : moved.expression) e.voice = 0;
    if (from == to) {
        mutate(from, [voice, newKey](auto& trigger) {
            if (auto* single = std::get_if<blokkily::Note>(&trigger.musical_data))
                single->key = static_cast<std::int16_t>(newKey);
            else {
                auto& chord = std::get<blokkily::Chord>(trigger.musical_data);
                chord.intervals[voice] = static_cast<std::int16_t>(newKey - chord.root);
                rebase_roll_chord(chord);
            }
        });
    } else {
        std::optional<blokkily::Trigger> target;
        if (const auto* occupant = triggerAt(to)) {
            target = *occupant;
            append_roll_voice(*target, moved);
        }
        const bool keep_source = remove_roll_voice(source, voice);
        song_->checkpoint();
        beginResetModel();
        if (keep_source) (void)pattern().update(source.id, source);
        else (void)pattern().remove(source.id);
        if (target) (void)pattern().update(target->id, *target);
        else (void)pattern().add(moved);
        endResetModel();
        emit patternChanged();
        emit contentChanged();
    }
    selectStep(to);
    return true;
}

void PatternModel::clearStep(int step) { (void)setStep(step, false); }

void PatternModel::setStepDuration(int step, int ticks) {
    const auto bounded = qBound(24, ticks, 1920);
    const auto* existing = triggerAt(step);
    if (existing == nullptr || existing->duration == bounded) return;
    mutate(step, [bounded](blokkily::Trigger& trigger) {
        // A chord whose voices are held for different times keeps their
        // proportions: its longest voice takes the new length.
        if (auto* chord = std::get_if<blokkily::Chord>(&trigger.musical_data);
            chord != nullptr && !chord->durations.empty()) {
            const auto longest = std::max<blokkily::Tick>(
                1, *std::max_element(chord->durations.begin(), chord->durations.end()));
            for (auto& length : chord->durations)
                length = std::max<blokkily::Tick>(1, length * bounded / longest);
        }
        trigger.duration = bounded;
    }, QStringLiteral("duration"));
}

void PatternModel::setSelectedDuration(int ticks) { setStepDuration(selected_step_, ticks); }

void PatternModel::setStepVelocity(int step, double velocity) {
    selectStep(step);
    setSelectedVelocity(velocity);
}

QString PatternModel::stepLyric(int step) const {
    const auto* trigger = triggerAt(step);
    return trigger == nullptr ? QString() : QString::fromStdString(trigger->lyric);
}

void PatternModel::setStepLyric(int step, const QString& syllable) {
    const auto* existing = triggerAt(step);
    const std::string text = blokkily::notation::fit_lyric(syllable.trimmed().toStdString());
    if (existing == nullptr || existing->lyric == text) return;
    song_->checkpoint();
    beginResetModel();
    auto replacement = *existing;
    replacement.lyric = text;
    (void)pattern().update(replacement.id, replacement);
    endResetModel();
    // Nothing that sounds reads a lyric: the engine is not recompiled.
    emit patternChanged();
}

int PatternModel::setLyrics(const QString& text, int part) {
    auto& patterns = song_->song().patterns;
    const bool other = part >= 0 && static_cast<std::size_t>(part) < patterns.size();
    auto& target = other ? patterns[static_cast<std::size_t>(part)].pattern : pattern();
    const auto syllables = blokkily::notation::split_lyrics(text.toStdString());
    // The notes in time order, one per onset: notes that start together are
    // sung as one, on the first of them.
    std::vector<std::pair<blokkily::EventId, std::string>> wanted;
    blokkily::Tick last = -1;
    std::size_t next = 0;
    for (const auto& trigger : target.events()) {
        std::string syllable;
        if (trigger.start != last && next < syllables.size()) syllable = syllables[next++];
        last = trigger.start;
        if (trigger.lyric != syllable) wanted.emplace_back(trigger.id, syllable);
    }
    if (!wanted.empty()) {
        song_->checkpoint();
        beginResetModel();
        for (const auto& [id, syllable] : wanted) {
            auto replacement = *target.find(id);
            replacement.lyric = syllable;
            (void)target.update(id, replacement);
        }
        endResetModel();
        emit patternChanged(); // not contentChanged: lyrics are not heard
    }
    return static_cast<int>(next);
}

namespace {

// One syllable per onset, as setLyrics lays them back: the first one sung at
// each time a note starts, "_" for an onset with none before the last sung.
QString lyrics_line(const blokkily::Pattern& pattern) {
    std::vector<std::string> onsets;
    blokkily::Tick last = -1;
    for (const auto& trigger : pattern.events()) {
        if (trigger.start != last) onsets.emplace_back();
        last = trigger.start;
        if (!onsets.back().empty() || trigger.lyric.empty()) continue;
        std::string syllable;
        for (const char c : trigger.lyric) {
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') syllable += "\xC2\xA0";
            else syllable += c;
        }
        onsets.back() = syllable == "-" ? "_" : syllable;
    }
    while (!onsets.empty() && onsets.back().empty()) onsets.pop_back();
    for (auto& syllable : onsets)
        if (syllable.empty()) syllable = "_";
    return QString::fromStdString(blokkily::notation::join_lyrics(onsets));
}

} // namespace

QString PatternModel::lyricsText() const { return lyrics_line(pattern()); }

QString PatternModel::lyricsTextOf(int part) const {
    const auto& patterns = song_->song().patterns;
    if (part < 0 || static_cast<std::size_t>(part) >= patterns.size()) return lyricsText();
    return lyrics_line(patterns[static_cast<std::size_t>(part)].pattern);
}

void PatternModel::copySelected() {
    const auto* existing = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
    has_clipboard_ = true;
    if (existing != nullptr) clipboard_ = *existing;
    else clipboard_.reset();
}

bool PatternModel::pasteSelected() {
    if (!has_clipboard_ || selected_step_ < 0 || selected_step_ >= stepCount()) return false;
    if (!clipboard_) {
        if (triggerAt(selected_step_) == nullptr) return true;
        clearStep(selected_step_);
        return true;
    }
    song_->checkpoint();
    beginResetModel();
    if (const auto* existing = triggerAt(selected_step_)) (void)pattern().remove(existing->id);
    auto placed = *clipboard_;
    placed.start = selected_step_ * ticks_per_step;
    (void)pattern().add(placed);
    endResetModel();
    emit patternChanged();
    emit contentChanged();
    announceCursor();
    return true;
}

bool PatternModel::duplicateSelected() {
    if (selected_step_ < 0 || selected_step_ >= stepCount() - 1) return false;
    if (triggerAt(selected_step_) == nullptr) return false;
    copySelected();
    selectStep(selected_step_ + 1);
    return pasteSelected();
}

// The rows' triggers, every one a step holds (a file may put two on one
// step, or one off the grid), keyed by row and keeping where in the row
// each sits, so shifting rows moves everything and straightens nothing.
std::vector<std::vector<blokkily::Trigger>> PatternModel::rows() const {
    std::vector<std::vector<blokkily::Trigger>> held(static_cast<std::size_t>(stepCount()));
    for (const auto& event : pattern().events()) {
        const auto row = static_cast<std::size_t>(event.start / ticks_per_step);
        if (row < held.size()) held[row].push_back(event);
    }
    return held;
}

void PatternModel::shiftRows(const std::vector<std::vector<blokkily::Trigger>>& held, int from,
                             int by) {
    const auto living = pattern().events();
    std::vector<blokkily::EventId> ids;
    ids.reserve(living.size());
    for (const auto& event : living) ids.push_back(event.id);
    for (const auto id : ids) (void)pattern().remove(id);
    for (int index = 0; index < stepCount(); ++index) {
        const int target = index < from ? index : index + by;
        if (target < 0 || target >= stepCount()) continue;
        for (auto moved : held[static_cast<std::size_t>(index)]) {
            moved.start += static_cast<blokkily::Tick>(target - index) * ticks_per_step;
            // A partial last row cannot hold what sat late in a whole one.
            if (moved.start < 0 || moved.start >= pattern().length()) continue;
            (void)pattern().add(moved);
        }
    }
}

bool PatternModel::insertStep(int step) {
    if (step < 0 || step >= stepCount()) return false;
    const auto held = rows();
    song_->checkpoint();
    beginResetModel();
    // Rows at and after the cursor move down one; the last row falls off.
    shiftRows(held, step, 1);
    endResetModel();
    selected_step_ = step;
    emit patternChanged();
    emit contentChanged();
    announceCursor();
    return true;
}

bool PatternModel::deleteAndShift(int step) {
    if (step < 0 || step >= stepCount()) return false;
    auto held = rows();
    // The row under the cursor goes; later rows pull up into the hole and
    // the last row becomes empty.
    held[static_cast<std::size_t>(step)].clear();
    song_->checkpoint();
    beginResetModel();
    shiftRows(held, step + 1, -1);
    endResetModel();
    selected_step_ = step;
    emit patternChanged();
    emit contentChanged();
    announceCursor();
    return true;
}

std::vector<blokkily::TunedPitch> PatternModel::pitchesAt(int step) const {
    const auto* trigger = triggerAt(step);
    if (trigger == nullptr) return {};
    if (const auto* note = std::get_if<blokkily::Note>(&trigger->musical_data))
        return {{note->key, note->cents}};
    const auto& chord = std::get<blokkily::Chord>(trigger->musical_data);
    std::vector<blokkily::TunedPitch> pitches;
    pitches.reserve(chord.intervals.size());
    for (std::size_t voice = 0; voice < chord.intervals.size(); ++voice)
        pitches.push_back({static_cast<std::int16_t>(chord.root + chord.intervals[voice]),
                           voice < chord.cents.size() ? chord.cents[voice] : 0.0});
    return pitches;
}

namespace {
// A step written by a playable surface. Everything but the pitch is the same
// for a note and for a chord, so both go on through one place.
blokkily::Trigger played_trigger(int step, blokkily::Tick ticks_per_step) {
    blokkily::Trigger trigger;
    trigger.start = step * ticks_per_step;
    trigger.duration = 96;
    return trigger;
}
} // namespace

void PatternModel::placeNote(int step, const blokkily::Note& note) {
    if (step < 0 || step >= stepCount()) return;
    auto trigger = played_trigger(step, ticks_per_step);
    trigger.musical_data = note;
    if (const auto* existing = triggerAt(step);
        existing != nullptr && std::holds_alternative<blokkily::Note>(existing->musical_data)) {
        const auto& held = std::get<blokkily::Note>(existing->musical_data);
        // Writing the pitch a step already has is not an edit, and a drag that
        // passes back over its starting lane must not fill history with them.
        if (held.key == note.key && held.cents == note.cents && held.velocity == note.velocity) {
            selected_step_ = step;
            announceCursor();
            return;
        }
    }
    song_->checkpoint();
    beginResetModel();
    if (const auto* existing = triggerAt(step)) {
        // Playing over a step replaces its pitch and keeps everything else the
        // producer set on it: its locks, its ratchets, its microtiming.
        auto replacement = *existing;
        replacement.musical_data = note;
        (void)pattern().update(replacement.id, replacement);
    } else {
        (void)pattern().add(trigger);
    }
    endResetModel();
    selected_step_ = step;
    emit patternChanged();
    emit contentChanged();
    announceCursor();
    emitBusEvent(blokkily::guide::EventKind::note_added,
                 blokkily::guide::Narrator::note_name(note.key) + " at step " +
                     std::to_string(step + 1));
}

void PatternModel::notifyRecorded() {
    refresh();
    emit contentChanged();
}

void PatternModel::placeChord(int step, const blokkily::Chord& chord) {
    if (step < 0 || step >= stepCount()) return;
    auto trigger = played_trigger(step, ticks_per_step);
    trigger.musical_data = chord;
    song_->checkpoint();
    beginResetModel();
    if (const auto* existing = triggerAt(step)) {
        auto replacement = *existing;
        replacement.musical_data = chord;
        (void)pattern().update(replacement.id, replacement);
    } else {
        (void)pattern().add(trigger);
    }
    endResetModel();
    selected_step_ = step;
    emit patternChanged();
    emit contentChanged();
    announceCursor();
    emitBusEvent(blokkily::guide::EventKind::note_added,
                 "chord at step " + std::to_string(step + 1));
}

void PatternModel::mutate(int step, const std::function<void(blokkily::Trigger&)>& edit,
                          const QString& merge) {
    const auto* existing = triggerAt(step);
    if (existing == nullptr) return;
    blokkily::Trigger replacement = *existing;
    edit(replacement);
    song_->checkpoint(merge.isEmpty() ? QString() : QString("%1:%2").arg(merge).arg(step));
    if (replacement.start == existing->start) {
        // Still where it starts, so still the same row: only that row is
        // told, and the editors keep every other note's delegate.
        const auto events = pattern().events();
        const auto row = static_cast<int>(existing - events.data());
        (void)pattern().update(replacement.id, replacement);
        emit dataChanged(index(row), index(row));
    } else {
        beginResetModel();
        (void)pattern().update(replacement.id, replacement);
        endResetModel();
    }
    emit patternChanged();
    emit contentChanged();
    announceCursor();
}

void PatternModel::transposeSelected(int semitones) {
    mutate(selected_step_, [semitones](blokkily::Trigger& trigger) {
        transpose_trigger(trigger, semitones);
    });
}

void PatternModel::setSelectedVelocity(double velocity) {
    mutate(selected_step_, [velocity](blokkily::Trigger& trigger) {
        const auto bounded = static_cast<float>(qBound(0.0, velocity, 1.0));
        if (auto* note = std::get_if<blokkily::Note>(&trigger.musical_data))
            note->velocity = bounded;
        else
            scale_chord_velocity(std::get<blokkily::Chord>(trigger.musical_data), bounded);
    }, QStringLiteral("velocity"));
}

void PatternModel::setSelectedVoiceVelocity(int voice, double velocity) {
    const auto* existing = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
    if (existing == nullptr) return;
    const auto* chord = std::get_if<blokkily::Chord>(&existing->musical_data);
    // A note has one voice, and its velocity is the step's.
    if (chord == nullptr) {
        if (voice == 0) setSelectedVelocity(velocity);
        return;
    }
    if (voice < 0 || static_cast<std::size_t>(voice) >= chord->intervals.size()) return;
    const auto bounded = static_cast<float>(qBound(0.0, velocity, 1.0));
    if (blokkily::voice_velocity(*chord, static_cast<std::size_t>(voice)) == bounded) return;
    mutate(selected_step_, [voice, bounded](blokkily::Trigger& trigger) {
        auto& edited = std::get<blokkily::Chord>(trigger.musical_data);
        // The first voice struck apart gives every voice a velocity of its own,
        // starting from the one they all shared.
        if (edited.velocities.empty())
            edited.velocities.assign(edited.intervals.size(), edited.velocity);
        edited.velocities[static_cast<std::size_t>(voice)] = bounded;
    }, QStringLiteral("voicevel%1").arg(voice));
}

void PatternModel::setSelectedProbability(double probability) {
    mutate(selected_step_, [probability](blokkily::Trigger& trigger) {
        trigger.probability = static_cast<float>(qBound(0.0, probability, 1.0));
    }, QStringLiteral("probability"));
}

void PatternModel::setSelectedRatchets(int ratchets) {
    mutate(selected_step_, [ratchets](blokkily::Trigger& trigger) {
        trigger.ratchets = static_cast<std::uint8_t>(qBound(1, ratchets, 16));
    });
}

void PatternModel::setSelectedMicroOffset(int ticks) {
    mutate(selected_step_, [ticks](blokkily::Trigger& trigger) {
        trigger.micro_offset = qBound(-59, ticks, 59);
    }, QStringLiteral("micro"));
}

void PatternModel::invertSelected(int turns) {
    const auto* existing = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
    if (existing == nullptr) return;
    blokkily::Trigger turned = *existing;
    if (!invert_chord(turned, turns)) return;
    mutate(selected_step_, [&turned](blokkily::Trigger& trigger) { trigger = turned; });
}

void PatternModel::setSelectedStrum(int ticks) {
    const auto* existing = selected_step_ < 0 ? nullptr : triggerAt(selected_step_);
    if (existing == nullptr || !std::holds_alternative<blokkily::Chord>(existing->musical_data))
        return;
    mutate(selected_step_, [ticks](blokkily::Trigger& trigger) {
        std::get<blokkily::Chord>(trigger.musical_data).strum = qBound(0, ticks, 60);
    }, QStringLiteral("strum"));
}

void PatternModel::setSelectedPlayOnLoop(int loop) {
    mutate(selected_step_, [loop](blokkily::Trigger& trigger) {
        trigger.play_on_loop = static_cast<std::uint8_t>(qBound(0, loop, 8));
    });
}

void PatternModel::setSelectedLock(int index, double value, bool modulation) {
    mutate(selected_step_, [index, value, modulation](blokkily::Trigger& trigger) {
        const auto kind = modulation ? blokkily::ParameterLock::Kind::modulation
                                     : blokkily::ParameterLock::Kind::automation;
        const auto bounded = qBound(0.0, value, 1.0);
        const auto parameter = std::max(0, index);
        // What the lock targets stays: a turn of its value is not a new lock.
        if (!trigger.locks.empty() && trigger.locks.front().parameter_index == parameter) {
            auto lock = trigger.locks.front();
            lock.value = bounded;
            lock.kind = kind;
            trigger.locks = {lock};
            return;
        }
        trigger.locks = {{"level", parameter, bounded, kind}};
    }, QStringLiteral("lock"));
}

void PatternModel::setSelectedLockTarget(int slot, int parameter, const QString& name) {
    setSelectedLockTargetOn(QStringLiteral("track"), 0, slot, parameter, name);
}

void PatternModel::setSelectedLockTargetOn(const QString& kind, int bus, int slot, int parameter,
                                           const QString& name) {
    const auto bus_kind = kind == "return"   ? blokkily::BusKind::ret
                          : kind == "master" ? blokkily::BusKind::master
                                             : blokkily::BusKind::track;
    // A return's or the master's insert: there is no instrument there.
    if (bus_kind != blokkily::BusKind::track && slot < 0) return;
    mutate(selected_step_, [=, &name](blokkily::Trigger& trigger) {
        blokkily::ParameterLock lock;
        if (!trigger.locks.empty()) lock = trigger.locks.front();
        else lock.value = 0.5;
        lock.bus_kind = bus_kind;
        lock.bus = bus_kind == blokkily::BusKind::ret ? static_cast<std::uint32_t>(std::max(0, bus)) : 0;
        lock.slot = std::max(-1, slot);
        lock.parameter_index = std::max(0, parameter);
        lock.parameter_id = name.isEmpty() ? std::string("level") : name.toStdString();
        trigger.locks = {lock};
    });
}

void PatternModel::clearSelectedLock() {
    mutate(selected_step_, [](blokkily::Trigger& trigger) { trigger.locks.clear(); });
}

bool PatternModel::lockStep(int step, const blokkily::ParameterLock& lock) {
    if (triggerAt(step) == nullptr) return false;
    mutate(step, [&lock](blokkily::Trigger& trigger) {
        const auto same = std::find_if(trigger.locks.begin(), trigger.locks.end(),
                                       [&lock](const blokkily::ParameterLock& held) {
                                           return held.slot == lock.slot &&
                                                  held.bus_kind == lock.bus_kind &&
                                                  held.bus == lock.bus &&
                                                  held.parameter_index == lock.parameter_index;
                                       });
        if (same != trigger.locks.end()) *same = lock;
        else trigger.locks.push_back(lock);
    });
    return true;
}

bool PatternModel::clearStepLocks(int step) {
    if (triggerAt(step) == nullptr) return false;
    mutate(step, [](blokkily::Trigger& trigger) { trigger.locks.clear(); });
    return true;
}

int PatternModel::quantizePattern(int gridTicks, double strength) {
    auto edited = pattern();
    const auto result = blokkily::quantize_pattern(edited, gridTicks, strength, ticks_per_step);
    if (result.changed > 0) replace(std::move(edited));
    return result.changed;
}

int PatternModel::humanizePattern(int timingTicks, double velocity, int seed) {
    auto edited = pattern();
    const auto result = blokkily::humanize_pattern(edited, timingTicks, static_cast<float>(velocity),
                                                   static_cast<std::uint32_t>(seed), ticks_per_step);
    if (result.changed > 0) replace(std::move(edited));
    return result.changed;
}

void PatternModel::replace(blokkily::Pattern replacement) {
    song_->checkpoint();
    beginResetModel();
    pattern() = std::move(replacement);
    endResetModel();
    emit patternChanged();
    emit contentChanged();
    announceCursor();
}

// --- Several notes (features/note_selection.feature) -----------------------

void PatternModel::noteSelectionMoved() {
    selected_notes_part_ = song_ != nullptr ? song_->currentPattern() : -1;
    ++note_selection_revision_;
    emit noteSelectionChanged();
}

bool PatternModel::isNoteSelected(int step, int key) const {
    if (song_ == nullptr || selected_notes_part_ != song_->currentPattern()) return false;
    return std::find(selected_notes_.begin(), selected_notes_.end(), std::pair{step, key}) !=
           selected_notes_.end();
}

void PatternModel::selectNote(int step, int key, bool toggle) {
    if (rollNoteDuration(step, key) <= 0) return;
    if (song_ == nullptr || selected_notes_part_ != song_->currentPattern()) selected_notes_.clear();
    const auto chosen = std::pair{step, key};
    const auto found = std::find(selected_notes_.begin(), selected_notes_.end(), chosen);
    if (!toggle) selected_notes_ = {chosen};
    else if (found != selected_notes_.end()) selected_notes_.erase(found);
    else selected_notes_.push_back(chosen);
    noteSelectionMoved();
}

int PatternModel::selectNotesIn(int fromStep, int toStep, int lowKey, int highKey, bool add) {
    if (fromStep > toStep) std::swap(fromStep, toStep);
    if (lowKey > highKey) std::swap(lowKey, highKey);
    if (!add || song_ == nullptr || selected_notes_part_ != song_->currentPattern()) selected_notes_.clear();
    for (const auto& note : allNotes()) {
        const auto& [step, key] = note;
        if (step < fromStep || step > toStep || key < lowKey || key > highKey) continue;
        if (std::find(selected_notes_.begin(), selected_notes_.end(), note) == selected_notes_.end())
            selected_notes_.push_back(note);
    }
    noteSelectionMoved();
    return noteSelectionCount();
}

int PatternModel::selectAllNotes() {
    return selectNotesIn(0, std::max(0, stepCount() - 1), 0, 127, false);
}

int PatternModel::invertNoteSelection() {
    std::vector<std::pair<int, int>> rest;
    for (const auto& [step, key] : allNotes())
        if (!isNoteSelected(step, key)) rest.emplace_back(step, key);
    selected_notes_ = std::move(rest);
    noteSelectionMoved();
    return noteSelectionCount();
}

int PatternModel::togglePitchSelection(int key) {
    if (!isPitchChosen(key)) return selectNotesIn(0, std::max(0, stepCount() - 1), key, key, true);
    std::erase_if(selected_notes_, [key](const auto& note) { return note.second == key; });
    noteSelectionMoved();
    return noteSelectionCount();
}

bool PatternModel::isPitchChosen(int key) const {
    bool sounds = false;
    for (const auto& [step, pitch] : allNotes()) {
        if (pitch != key) continue;
        if (!isNoteSelected(step, pitch)) return false;
        sounds = true;
    }
    return sounds;
}

std::vector<std::pair<int, int>> PatternModel::allNotes() const {
    std::vector<std::pair<int, int>> found;
    for (const auto& event : pattern().events()) {
        const auto step = static_cast<int>(event.start / ticks_per_step);
        for (const auto& key : voice_keys(event)) found.emplace_back(step, key.toInt());
    }
    return found;
}

void PatternModel::forEachChosenNote(const std::function<void(int step, int key)>& visit) const {
    if (song_ == nullptr || selected_notes_part_ != song_->currentPattern()) return;
    // A copy, so a visit that edits the pattern cannot pull the list from
    // under the loop.
    const auto chosen = selected_notes_;
    for (const auto& [step, key] : chosen)
        if (rollNoteDuration(step, key) > 0) visit(step, key);
}

void PatternModel::editAsOneStep(const std::function<void()>& edit) {
    const bool own = !song_->gestureOpen();
    if (own) song_->beginGesture();
    moving_notes_ = true;
    edit();
    moving_notes_ = false;
    if (own) song_->endGesture();
}

void PatternModel::clearNoteSelection() {
    if (selected_notes_.empty()) return;
    selected_notes_.clear();
    noteSelectionMoved();
}

std::optional<blokkily::Trigger> PatternModel::rollNoteTrigger(int step, int key) const {
    const auto* existing = triggerAt(step);
    if (existing == nullptr) return std::nullopt;
    const int voice = roll_voice(*existing, key);
    if (voice < 0) return std::nullopt;
    auto note_trigger = *existing;
    blokkily::Note note;
    if (const auto* single = std::get_if<blokkily::Note>(&existing->musical_data)) {
        note = *single;
    } else {
        const auto& chord = std::get<blokkily::Chord>(existing->musical_data);
        note.velocity = blokkily::voice_velocity(chord, static_cast<std::size_t>(voice));
        note.cents = voice < static_cast<int>(chord.cents.size()) ? chord.cents[static_cast<std::size_t>(voice)] : 0.0;
    }
    note.key = static_cast<std::int16_t>(key);
    note_trigger.musical_data = note;
    note_trigger.duration = rollNoteDuration(step, key);
    std::erase_if(note_trigger.expression, [voice](const auto& e) {
        return e.voice != static_cast<std::size_t>(voice);
    });
    for (auto& e : note_trigger.expression) e.voice = 0;
    return note_trigger;
}

bool PatternModel::insertRollNote(int step, const blokkily::Trigger& note) {
    if (step < 0 || step >= stepCount()) return false;
    const auto key = std::get<blokkily::Note>(note.musical_data).key;
    if (rollNoteDuration(step, key) > 0) return false;
    if (triggerAt(step) != nullptr) {
        mutate(step, [&note](auto& trigger) { append_roll_voice(trigger, note); });
        return true;
    }
    auto placed = note;
    placed.start = step * ticks_per_step;
    song_->checkpoint();
    beginResetModel();
    (void)pattern().add(placed);
    endResetModel();
    emit patternChanged();
    emit contentChanged();
    return true;
}

int PatternModel::deleteSelectedNotes() {
    if (song_ == nullptr || selected_notes_part_ != song_->currentPattern()) return 0;
    int removed = 0;
    const bool own = !song_->gestureOpen();
    if (own) song_->beginGesture();
    moving_notes_ = true;
    for (const auto& [step, key] : selected_notes_) {
        if (rollNoteDuration(step, key) <= 0) continue;
        eraseRollNote(step, key);
        ++removed;
    }
    moving_notes_ = false;
    if (own) song_->endGesture();
    selected_notes_.clear();
    noteSelectionMoved();
    return removed;
}

bool PatternModel::moveSelectedNotes(int steps, int keys) {
    if (song_ == nullptr || selected_notes_part_ != song_->currentPattern() || selected_notes_.empty())
        return false;
    if (steps == 0 && keys == 0) return true;
    // Every note lands inside the pattern, on a place that is free or that a
    // note being moved is leaving.
    for (const auto& [step, key] : selected_notes_) {
        const int to = step + steps;
        const int pitch = key + keys;
        if (to < 0 || to >= stepCount() || pitch < 0 || pitch > 127) return false;
        if (rollNoteDuration(to, pitch) > 0 && !isNoteSelected(to, pitch)) return false;
    }
    // The note furthest along the move goes first, so each lands on a place
    // the one before it has already left.
    auto order = selected_notes_;
    std::sort(order.begin(), order.end(), [steps, keys](const auto& a, const auto& b) {
        return a.first * steps + a.second * keys > b.first * steps + b.second * keys;
    });
    const bool own = !song_->gestureOpen();
    if (own) song_->beginGesture();
    moving_notes_ = true;
    for (const auto& [step, key] : order) (void)moveRollNote(step, key, step + steps, key + keys);
    moving_notes_ = false;
    if (own) song_->endGesture();
    for (auto& [step, key] : selected_notes_) {
        step += steps;
        key += keys;
    }
    noteSelectionMoved();
    return true;
}

void PatternModel::copySelectedNotes() {
    if (song_ == nullptr || selected_notes_part_ != song_->currentPattern() || selected_notes_.empty())
        return;
    int first = stepCount();
    for (const auto& [step, key] : selected_notes_) first = std::min(first, step);
    note_clipboard_.clear();
    for (const auto& [step, key] : selected_notes_)
        if (auto note = rollNoteTrigger(step, key)) note_clipboard_.emplace_back(step - first, *note);
    ++note_selection_revision_;
    emit noteSelectionChanged();
}

int PatternModel::pasteNotes(int step) {
    if (note_clipboard_.empty() || step < 0) return 0;
    // What was pasted is what is chosen, to move or paste again.
    selected_notes_ = placeNotes(note_clipboard_, step);
    noteSelectionMoved();
    return noteSelectionCount();
}

std::vector<std::pair<int, int>> PatternModel::placeNotes(
    const std::vector<std::pair<int, blokkily::Trigger>>& notes, int step) {
    std::vector<std::pair<int, int>> placed;
    editAsOneStep([&] {
        for (const auto& [offset, note] : notes) {
            const int to = step + offset;
            if (insertRollNote(to, note))
                placed.emplace_back(to, std::get<blokkily::Note>(note.musical_data).key);
        }
    });
    return placed;
}

bool PatternModel::nudgeSelectedNotes(int ticks) {
    // A chord's voices share one trigger, so each step is nudged once.
    std::set<int> steps;
    forEachChosenNote([&steps](int step, int) { steps.insert(step); });
    const auto nudged = [ticks](const blokkily::Trigger& trigger) {
        return qBound(-59, trigger.micro_offset + ticks, 59);
    };
    std::erase_if(steps, [&](int step) {
        const auto* trigger = triggerAt(step);
        return nudged(*trigger) == trigger->micro_offset;
    });
    if (steps.empty()) return false;
    editAsOneStep([&] {
        for (const int step : steps)
            mutate(step, [&nudged](blokkily::Trigger& trigger) { trigger.micro_offset = nudged(trigger); });
    });
    return true;
}

bool PatternModel::lengthenSelectedNotes(int deltaTicks) {
    constexpr int shortest = 30;
    constexpr int longest = 1920;
    struct Resize { int step; int key; int ticks; };
    std::vector<Resize> resizes;
    forEachChosenNote([&](int step, int key) {
        const int length = rollNoteDuration(step, key);
        // A press one way never moves a note the other: one drawn past either
        // bound is left where it is.
        const int next = deltaTicks > 0 ? std::max(length, std::min(longest, length + deltaTicks))
                                        : std::min(length, std::max(shortest, length + deltaTicks));
        if (next != length) resizes.push_back({step, key, next});
    });
    if (resizes.empty()) return false;
    editAsOneStep([&] {
        for (const auto& [step, key, ticks] : resizes) resizeRollNote(step, key, ticks);
    });
    return true;
}

int PatternModel::duplicateSelectedNotes() {
    std::vector<std::pair<int, blokkily::Trigger>> phrase;
    int first = stepCount();
    blokkily::Tick end = 0;
    forEachChosenNote([&](int step, int key) {
        const auto note = rollNoteTrigger(step, key);
        if (!note) return;
        first = std::min(first, step);
        end = std::max(end, step * ticks_per_step + note->duration);
        phrase.emplace_back(step, *note);
    });
    if (phrase.empty()) return 0;
    for (auto& [step, note] : phrase) step -= first;
    // The repeat comes in on the beat after the phrase, the way it would be
    // played again, rather than on whichever step its last note lets go.
    const blokkily::Tick beat = pattern().ticks_per_beat();
    const blokkily::Tick span = (end - first * ticks_per_step + beat - 1) / beat * beat;
    const auto placed = placeNotes(phrase, first + static_cast<int>(span / ticks_per_step));
    if (placed.empty()) return 0;
    selected_notes_ = placed;
    noteSelectionMoved();
    return noteSelectionCount();
}
