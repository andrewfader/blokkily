// features/undo_history.feature, run by bdd_undo_history: history is a tree.
// An edit after an undo starts a branch and the steps undone stay; the
// rendered HISTORY panel lists every step by what it changed, and a click on
// one puts the song as it was there, whichever branch it is on. UNDO and
// REDO name the step they would take, and an undo or redo from the keys or
// the chips says in a notice what came back.
#include "verify/harness.hpp"

#include "song_model.hpp"

#include <QCoreApplication>

#include <iostream>
#include <source_location>

namespace blokkily::verify {
namespace {

void run_undo_history(VerifyContext& ctx) {
    auto& c = ctx.controller;
    auto& song = ctx.song;
    auto* const window = ctx.window;
    const auto check = [&](bool ok, std::source_location loc = std::source_location::current()) {
        if (!ok) std::cerr << "undo history failed at " << loc.line() << '\n';
        ctx.check(ok);
    };
    const auto layout = [&] { QCoreApplication::processEvents(); (void)window->grabWindow(); };
    const auto name = [&] { return QString::fromStdString(song.song().tracks.at(0).name); };
    const auto gain = [&] { return song.song().tracks.at(0).mix.gain_db; };
    const auto entries = [&] { return song.history(); };
    const auto find = [&](const QString& label) -> QVariantMap {
        for (const auto& entry : entries())
            if (entry.toMap().value("label").toString() == label) return entry.toMap();
        return {};
    };

    check(c.verifyClap(ctx.parser.value("clap-fixture")));
    song.clearHistory();
    layout();
    check(!song.canUndo() && !song.canRedo() && entries().size() == 1);

    // Three steps on one line, then back one and a fourth: a branch.
    song.renameTrack(0, QStringLiteral("ONE"));
    song.renameTrack(0, QStringLiteral("TWO"));
    song.setTrackGain(0, -6.0);
    check(name() == "TWO" && gain() == -6.0);
    check(song.undo() && song.undo());
    check(name() == "ONE" && song.canRedo());
    song.setTrackGain(0, -12.0);
    check(name() == "ONE" && gain() == -12.0 && !song.canRedo());
    const auto listed = entries();
    for (const auto& entry : listed) {
        const auto map = entry.toMap();
        std::cerr << std::string(static_cast<std::size_t>(map.value("depth").toInt()) * 2, ' ')
                  << map.value("label").toString().toStdString()
                  << (map.value("current").toBool() ? "  <" : "") << '\n';
    }
    check(listed.size() == 5);
    const auto two = find(QStringLiteral("Track renamed TWO"));
    check(!two.isEmpty() && two.value("depth").toInt() == 0 && !two.value("onPath").toBool());
    // The branch made after the undo sits under the step it went on from.
    QVariantMap branch;
    for (const auto& entry : listed)
        if (entry.toMap().value("current").toBool()) branch = entry.toMap();
    check(branch.value("label").toString().endsWith("mix changed") && branch.value("depth").toInt() == 1);
    ctx.reached("undo history: an edit after an undo starts a branch, and the steps undone stay");

    // Back to the undone line: the song is as it was there.
    check(song.jumpToHistory(two.value("id").toLongLong()));
    layout();
    check(name() == "TWO" && gain() == 0.0);
    check(song.redo() && gain() == -6.0);
    check(song.undo() && song.undo() && name() == "ONE" && gain() == 0.0);
    // Redo from there follows the line last taken, not the branch.
    check(song.redo() && name() == "TWO");
    ctx.reached("undo history: any step can be gone back to, and redo follows the way it was reached");

    // Ctrl+H opens the panel; a click on the branch's step goes there.
    ctx.chord_key(Qt::Key_H, Qt::ControlModifier);
    layout();
    auto* panel = window->findChild<QObject*>("historyPanel");
    check(panel != nullptr && panel->property("opened").toBool());
    QQuickItem* target = nullptr;
    for (int index = 0; index < 8; ++index)
        if (auto* step = ctx.named(QStringLiteral("historyStep%1").arg(index)))
            if (step->property("modelData").toMap().value("id").toLongLong() == branch.value("id").toLongLong())
                target = step;
    check(target != nullptr && VerifyContext::usable(target, 200, 18));
    check(ctx.save_screenshot());
    if (target != nullptr) ctx.click_at(target, {target->width() / 2, target->height() / 2}, Qt::LeftButton);
    layout();
    check(name() == "ONE" && gain() == -12.0);
    ctx.chord_key(Qt::Key_H, Qt::ControlModifier);
    layout();
    check(panel != nullptr && !panel->property("opened").toBool());
    ctx.reached("undo history: the HISTORY panel lists every step, and a click goes there");

    // UNDO and REDO say what they will take, in the history panel's words.
    auto* const undo_chip = ctx.named(QStringLiteral("undoButton"));
    auto* const redo_chip = ctx.named(QStringLiteral("redoButton"));
    check(undo_chip != nullptr && redo_chip != nullptr);
    if (undo_chip == nullptr || redo_chip == nullptr) return ctx.finish("the history chips are missing");
    const auto tip = [&](const QQuickItem* chip) { layout(); return chip->property("tip").toString(); };
    const auto undo_notices = [&] {
        QStringList texts;
        for (const auto& notice : c.notices())
            if (const auto text = notice.toMap().value("text").toString();
                text.startsWith(QStringLiteral("Undid")) || text.startsWith(QStringLiteral("Redid")))
                texts.push_back(text);
        return texts;
    };
    const auto latest_notice = [&] {
        const auto notices = c.notices();
        return notices.isEmpty() ? QString{} : notices.back().toMap().value("text").toString();
    };
    song.clearHistory();
    song.renameTrack(0, QStringLiteral("ONE"));
    song.renameTrack(0, QStringLiteral("TWO"));
    std::cerr << "UNDO says: " << tip(undo_chip).toStdString() << '\n';
    check(tip(undo_chip).contains(QStringLiteral("Track renamed TWO")) && tip(undo_chip).contains("Ctrl+Z"));
    ctx.reached("undo history: UNDO names the step it will take back");

    ctx.chord_key(Qt::Key_Z, Qt::ControlModifier);
    layout();
    check(name() == "ONE" && latest_notice() == QStringLiteral("Undid · Track renamed TWO"));
    check(tip(redo_chip).contains(QStringLiteral("Track renamed TWO")));
    ctx.chord_key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    layout();
    check(name() == "TWO" && latest_notice() == QStringLiteral("Redid · Track renamed TWO"));
    check(undo_notices().size() == 1);
    ctx.reached("undo history: an undo and a redo say what came back");

    song.renameTrack(0, QStringLiteral("RED"));
    song.renameTrack(0, QStringLiteral("GREEN"));
    song.renameTrack(0, QStringLiteral("BLUE"));
    for (int press = 0; press < 3; ++press) ctx.chord_key(Qt::Key_Z, Qt::ControlModifier);
    layout();
    check(name() == "TWO" && undo_notices() == QStringList{QStringLiteral("Undid · Track renamed RED")});
    ctx.reached("undo history: a run of undos shares one notice, naming the last step taken back");

    // CLEAR, then UNDO from the chip: the song and the notice both say so.
    c.addTrack();
    layout();
    const auto tracks = song.song().tracks.size();
    check(tracks >= 2);
    auto* clear_chip = ctx.named(QStringLiteral("clearButton"));
    check(clear_chip != nullptr);
    if (clear_chip != nullptr) ctx.click_at(clear_chip, {clear_chip->width() / 2, clear_chip->height() / 2}, Qt::LeftButton);
    layout();
    check(song.song().tracks.size() == 1 && tip(undo_chip).contains(QStringLiteral("Song cleared")));
    ctx.click_at(undo_chip, {undo_chip->width() / 2, undo_chip->height() / 2}, Qt::LeftButton);
    layout();
    check(song.song().tracks.size() == tracks && latest_notice() == QStringLiteral("Undid · Song cleared"));
    // The notice fades in; the screenshot waits until it can be read.
    VerifyContext::settle(300);
    const auto shot = ctx.parser.value("screenshot");
    if (!shot.isEmpty()) check(ctx.save_screenshot_to(shot.left(shot.size() - 4) + QStringLiteral("-notice.png")));
    ctx.reached("undo history: UNDO after CLEAR says the song came back");

    // Deleting the last track but one of an empty song leaves what CLEAR
    // leaves, but the producer deleted a track and UNDO says so.
    song.clearSong();
    song.addTrack(blokkily::InstrumentSlot{});
    check(song.deleteTrack(1));
    check(tip(undo_chip).contains(QStringLiteral("Track deleted")));
    ctx.reached("undo history: deleting a track from an empty song is not a clear");

    // A note lit and put out again in a cleared song leaves it as CLEAR
    // does too, but the producer erased a note.
    song.clearSong();
    layout();
    check(ctx.pattern.setStep(0, true, 60) && tip(undo_chip).contains(QStringLiteral("Note added")));
    // A second voice on a step that already plays is a note added as well.
    ctx.pattern.addRollNote(0, 64);
    check(tip(undo_chip).contains(QStringLiteral("Note added")));
    check(ctx.pattern.setStep(0, false, 60) && tip(undo_chip).contains(QStringLiteral("2 notes removed")));
    // A pattern made longer lengthens its clip, which nobody touched.
    check(song.setPatternSteps(32) && tip(undo_chip).contains(QStringLiteral("Pattern length changed")));
    ctx.reached("undo history: a step is named for the notes and the pattern it changed");

    // Each clip edit is named for what it did to the clip, so the undo of a
    // split, a join or a resize does not read as a clip placed or moved.
    song.clearSong();
    song.clearHistory();
    const auto names_step = [&](bool done, const char* expected) {
        layout();
        const auto said = tip(undo_chip);
        if (!done || !said.contains(QLatin1String(expected)))
            std::cerr << "expected UNDO to name \"" << expected << "\", it says: " << said.toStdString() << '\n';
        check(done && said.contains(QLatin1String(expected)));
    };
    names_step(song.setClipRepeats(0, 0, 4), "Clip lengthened");
    names_step(song.splitClipAt(0, 2), "Clip split");
    names_step(song.joinClipWithNext(0, 0), "Clips joined");
    names_step(song.setClipRepeats(0, 0, 2), "Clip shortened");
    names_step(song.moveClip(0, 0, 1), "Clip moved");
    ctx.reached("undo history: a clip's split, join and resize are named for what they did");

    // A fresh song has nothing to take back, and the chips say so, also to
    // a pointer resting on them: a dimmed chip is not a deaf one.
    song.clearHistory();
    layout();
    check(undo_chip->property("idle").toBool() && undo_chip->opacity() < 1.0);
    check(tip(undo_chip) == QStringLiteral("Nothing to undo") && tip(redo_chip) == QStringLiteral("Nothing to redo"));
    // Hover cannot be faked reliably offscreen, so this asks what hover
    // needs: a chip's pointer area that is live and listening for it. A
    // disabled chip's area is disabled with it, and its hint is never seen.
    const auto pointer_rests_on = [](const QQuickItem* chip) {
        for (const auto* child : chip->childItems())
            if (child->property("hoverEnabled").toBool()) return child->isEnabled();
        return false;
    };
    check(pointer_rests_on(undo_chip) && pointer_rests_on(redo_chip));
    // A click on a chip with nothing to take changes nothing and says nothing.
    const auto notices_before = c.notices().size();
    ctx.click_at(undo_chip, {undo_chip->width() / 2, undo_chip->height() / 2}, Qt::LeftButton);
    layout();
    check(!song.canUndo() && c.notices().size() == notices_before);
    ctx.reached("undo history: nothing to undo says so");

    ctx.finish("history is a tree that can be gone back along to any step");
}

[[maybe_unused]] const bool registered = register_scenario("undo_history", run_undo_history);

} // namespace
} // namespace blokkily::verify
