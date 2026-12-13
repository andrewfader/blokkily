// features/track_list.feature, run by bdd_track_list: the arrangement's track
// list sized by the pointer at its edge; a track muted, soloed, armed and renamed
// by M, S, A and F2 after a click on its name, Up and Down walking the tracks;
// and muted by the right button's menu. Everything is pointer and key events
// at the real window; a mute is heard through the production render callback.
#include "verify/harness.hpp"

#include <QCoreApplication>
#include <QWheelEvent>
#include <QMetaObject>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <source_location>

namespace blokkily::verify {
namespace {

blokkily::Song two_tracks() {
    // A note at the top of every sixteenth, so a block always holds a sounding one.
    blokkily::Pattern pattern(1920, 480);
    for (int step = 0; step < 16; ++step) {
        blokkily::Trigger trigger;
        trigger.start = step * 120;
        trigger.duration = 110;
        trigger.musical_data = blokkily::Note{60, 1.0F, 0.0F};
        (void)pattern.add(trigger);
    }
    blokkily::Song song;
    song.patterns = {{"LOOP", std::move(pattern)}};
    song.tracks = {blokkily::Track{}, blokkily::Track{}};
    song.tracks[0].name = "A TRACK WITH QUITE A LONG NAME";
    song.tracks[1].name = "QUIET";
    song.clips = {{0, 0, 0, 8}};
    return song;
}

void run_track_list(VerifyContext& ctx) {
    auto& c = ctx.controller;
    auto& song = ctx.song;
    auto& pattern = ctx.pattern;
    auto* const window = ctx.window;
    const auto check = [&](bool ok, std::source_location loc = std::source_location::current()) {
        if (!ok) std::cerr << "track list failed at " << loc.line() << '\n';
        ctx.check(ok);
    };
    const auto layout = [&] { QCoreApplication::processEvents(); (void)window->grabWindow(); };
    const auto centre = [](QQuickItem* item) {
        return item ? QPointF(item->width() / 2, item->height() / 2) : QPointF();
    };
    const auto click = [&](QQuickItem* item, Qt::MouseButton button = Qt::LeftButton) {
        check(item != nullptr);
        if (item != nullptr) ctx.click_at(item, centre(item), button);
        layout();
    };
    // The points are fixed in the window when the press lands: the edge moves
    // with what it sizes.
    const auto drag = [&](QQuickItem* item, double dx) {
        if (item == nullptr) return;
        auto* scene = window->contentItem();
        const QPointF from = item->mapToScene(centre(item));
        ctx.mouse_at(scene, from, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        for (int step = 1; step <= 10; ++step) {
            ctx.mouse_at(scene, from + QPointF(dx * step / 10.0, 0), QEvent::MouseMove, Qt::NoButton,
                         Qt::LeftButton);
            layout();
        }
        ctx.mouse_at(scene, from + QPointF(dx, 0), QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        layout();
    };
    const auto muted = [&](int track) { return song.song().tracks.at(static_cast<std::size_t>(track)).mix.mute; };
    const auto header = [&](int track) { return ctx.named(QStringLiteral("trackHeader%1").arg(track)); };
    const auto scene_x = [](QQuickItem* item) { return item ? item->mapToScene(QPointF(0, 0)).x() : -1e6; };
    const auto notes_on_part = [&] {
        int count = 0;
        for (int step = 0; step < pattern.stepCount(); ++step) count += pattern.hasStep(step) ? 1 : 0;
        return count;
    };
    // The loudest sample over a few blocks of the production callback, after
    // the blocks a change takes to reach it.
    const auto heard = [&] {
        for (int block = 0; block < 4; ++block) (void)ctx.pump();
        float loudest = 0.0F;
        for (int block = 0; block < 8; ++block) loudest = std::max(loudest, ctx.pump());
        return loudest;
    };

    check(c.verifyClap(ctx.parser.value("clap-fixture")));
    check(c.engine() != nullptr && song.song().tracks.at(0).instrument.format == "CLAP");
    {
        const auto synth = song.song().tracks.at(0).instrument;
        auto session = two_tracks();
        for (auto& track : session.tracks) track.instrument = synth;
        song.replace(std::move(session));
        c.flushRecompile();
    }
    c.setTempo(120.0);
    song.selectTrack(1);
    check(window->setProperty("view", "ALL"));
    c.seekToBar(0);
    layout();

    // ------------------------------------------------- the edge sizes the list
    auto* const sizer = ctx.named("trackListSizer");
    auto* const view = ctx.named("arrangementView");
    auto* const scroll = ctx.named("arrangeScroll");
    check(VerifyContext::usable(sizer, 4, 100) && view != nullptr && scroll != nullptr);
    check(VerifyContext::usable(header(0), 60, 20));
    const double shipped = header(0) ? header(0)->width() : 0;
    check(shipped == 88);
    const auto bar = [&](int number) { return ctx.named(QStringLiteral("clip0-%1").arg(number)); };
    const double bar_shipped = bar(1) ? bar(1)->width() : 0;

    drag(sizer, 100);
    std::cerr << "list widened to " << (header(0) ? header(0)->width() : -1) << '\n';
    check(header(0) && header(0)->width() == shipped + 100);
    check(header(1) && header(1)->width() == shipped + 100);
    check(c.uiSettings().value("ui/trackListWidth").toInt() == shipped + 100);
    // The whole song still fits, in what the list has left it.
    check(bar(1) && bar(1)->width() < bar_shipped && VerifyContext::usable(bar(1), 40, 20));
    check(scroll && std::abs(scroll->property("contentWidth").toDouble() - scroll->width()) < 2);
    // Everything over the bars moved with them.
    auto* const ruler = ctx.named("rulerBar1");
    check(ruler && bar(1) && std::abs(scene_x(ruler) - scene_x(bar(1))) < 1);
    auto* const clip_lane = ctx.named("audioClipLane");
    check(clip_lane && std::abs(clip_lane->property("cellsX").toDouble() - (header(0)->width() + 2)) < 1);
    check(clip_lane && std::abs(scene_x(clip_lane) + clip_lane->property("cellsX").toDouble()
                                - scene_x(ctx.named("clip0-0"))) < 1);
    // A press right beside the edge is the first bar's, not the edge's: it
    // opens the clip there, which puts the playhead on that bar.
    {
        auto* first = ctx.named("clip0-0");
        c.seekToBar(3);
        layout();
        check(first != nullptr && ctx.transport.bar() == 3);
        if (first != nullptr) ctx.click_at(first, {1.5, first->height() / 2}, Qt::LeftButton);
        VerifyContext::settle(20);
        layout();
        check(ctx.transport.bar() == 0 && c.uiSettings().value("ui/trackListWidth").toInt() == shipped + 100);
    }
    check(ctx.save_screenshot());
    ctx.reached("track list: its edge widens it, and the bars and ruler follow");

    // Past the most it can take: half the view, and the bars keep the rest.
    drag(sizer, 2000);
    std::cerr << "list at most " << (header(0) ? header(0)->width() : -1) << " of " << scroll->width() << '\n';
    check(header(0) && header(0)->width() <= scroll->width() / 2 + 1 && header(0)->width() <= 320);
    drag(sizer, -2000);
    check(header(0) && header(0)->width() == 64);
    {
        const QPointF middle = centre(sizer);
        ctx.mouse_at(sizer, middle, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        ctx.mouse_at(sizer, middle, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        ctx.mouse_at(sizer, middle, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        ctx.mouse_at(sizer, middle, QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton);
        ctx.mouse_at(sizer, middle, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        layout();
    }
    check(header(0) && header(0)->width() == shipped && !c.uiSettings().contains("ui/trackListWidth"));
    ctx.reached("track list: it stops at half the view, and a double-click gives back its width");

    // --------------------------------------------------------- M, heard
    c.flushRecompile();
    c.seekToBar(0);
    c.togglePlayback();
    check(ctx.transport.playing());
    const float loud = heard();
    std::cerr << "heard unmuted " << loud << '\n';
    check(loud > 0.05F);

    click(header(0));
    check(song.selectedTrack() == 0 && !muted(0));
    check(view && view->property("headerHasKeys").toBool());
    const int notes_before = notes_on_part();
    const int rebuilds = c.rebuildCount();
    ctx.type_key(Qt::Key_M, QStringLiteral("m"));
    layout();
    check(muted(0));
    check(notes_on_part() == notes_before);
    auto* const button = ctx.named("trackMute0");
    check(VerifyContext::usable(button, 18, 16) && button->property("on").toBool());
    const float silent = heard();
    std::cerr << "heard muted " << silent << '\n';
    check(silent < 1e-3F);
    if (ctx.parser.isSet("screenshot")) {
        const QString path = ctx.parser.value("screenshot");
        // Capture the lit button after its colour transition.
        VerifyContext::settle(120);
        check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-muted.png")));
    }

    ctx.type_key(Qt::Key_M, QStringLiteral("m"));
    layout();
    check(!muted(0));
    const float back = heard();
    std::cerr << "heard unmuted again " << back << '\n';
    check(back > 0.05F);
    check(c.rebuildCount() == rebuilds);
    check(song.undo() && muted(0));
    check(song.undo() && !muted(0));
    layout();
    c.togglePlayback();
    (void)ctx.pump();
    ctx.reached("track list: M after a click on a track's name mutes it, heard, and M brings it back");

    // ------------------------------------------- M is a note everywhere else
    song.selectTrack(1);
    layout();
    check(notes_on_part() == 0);
    pattern.selectStep(0);
    // Straight after a click on the name, a phrase: Z ends it, so M is a note.
    click(header(1));
    check(view && view->property("headerHasKeys").toBool());
    ctx.type_key(Qt::Key_Z, QStringLiteral("z"));
    ctx.type_key(Qt::Key_M, QStringLiteral("m"));
    layout();
    check(!muted(1) && pattern.hasStep(0) && pattern.hasStep(1));
    check(view && !view->property("headerHasKeys").toBool());
    // The step cursor moved along (Up and Down walk the tracks instead).
    click(header(1));
    check(view && view->property("headerHasKeys").toBool());
    ctx.type_key(Qt::Key_Right, QString());
    layout();
    check(view && !view->property("headerHasKeys").toBool());
    const int step = pattern.selectedStep();
    ctx.type_key(Qt::Key_M, QStringLiteral("m"));
    layout();
    check(!muted(1) && pattern.hasStep(step));
    // A press anywhere else: here on the ruler, which only moves the playhead.
    click(header(1));
    check(view && view->property("headerHasKeys").toBool());
    if (auto* elsewhere = ctx.named("rulerBar0")) ctx.click_at(elsewhere, centre(elsewhere), Qt::LeftButton);
    layout();
    check(view && !view->property("headerHasKeys").toBool());
    const int next = pattern.selectedStep();
    ctx.type_key(Qt::Key_M, QStringLiteral("m"));
    layout();
    check(!muted(1) && pattern.hasStep(next));
    ctx.reached("track list: M is a note after a note typed, the cursor moved or a press elsewhere");

    // ------------------------------------------------- the right button
    // The second track has the notes just typed: out of the way, so what is
    // heard is the first track alone.
    song.toggleMute(1);
    song.selectTrack(1);
    layout();
    auto* const menu = window->findChild<QObject*>("trackMenu");
    auto* const mute_item = window->findChild<QQuickItem*>("trackMenuMute");
    auto* const rename_item = window->findChild<QQuickItem*>("trackMenuRename");
    check(menu && mute_item && rename_item);
    c.flushRecompile();
    c.seekToBar(0);
    c.togglePlayback();
    check(heard() > 0.05F);
    click(header(0), Qt::RightButton);
    VerifyContext::settle(50);
    layout();
    check(menu && menu->property("opened").toBool() && menu->property("target").toInt() == 0);
    check(mute_item && rename_item && mute_item->y() < rename_item->y());
    check(VerifyContext::usable(mute_item, 60, 16));
    if (ctx.parser.isSet("screenshot")) {
        const QString path = ctx.parser.value("screenshot");
        check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-menu.png")));
    }
    click(mute_item);
    VerifyContext::settle(50);
    layout();
    check(muted(0) && menu && !menu->property("opened").toBool());
    check(mute_item && mute_item->property("checked").toBool());
    const float silenced = heard();
    std::cerr << "heard after the menu's mute " << silenced << '\n';
    check(silenced < 1e-3F);
    // And the menu brings it back.
    click(header(0), Qt::RightButton);
    VerifyContext::settle(50);
    layout();
    click(mute_item);
    VerifyContext::settle(50);
    layout();
    check(!muted(0) && mute_item && !mute_item->property("checked").toBool());
    check(heard() > 0.05F);
    ctx.reached("track list: the right button's menu has Mute first, and it is heard");

    song.selectTrack(1);
    layout();
    check(button && button->isVisible() && !button->property("on").toBool());
    click(button);
    check(button && button->property("on").toBool() && song.selectedTrack() == 1);
    check(muted(0) && heard() < 1e-3F);
    click(button);
    check(!muted(0) && heard() > 0.05F);
    ctx.reached("track list: the M button mutes its own row during playback");

    for (const QString& name : {QStringLiteral("stemName0"), QStringLiteral("trackerChannelName0"),
                                QStringLiteral("mixerTrackName0"), QStringLiteral("launcherTrackName0")}) {
        if (name == "launcherTrackName0") check(window->setProperty("view", "LAUNCH"));
        song.selectTrack(1);
        layout();
        const int cursor = pattern.selectedStep();
        std::cerr << "track controls on " << name.toStdString() << '\n';
        check(VerifyContext::usable(ctx.named(name), 24, 12));
        click(ctx.named(name), Qt::RightButton);
        VerifyContext::settle(50);
        check(menu && menu->property("opened").toBool() && menu->property("target").toInt() == 0);
        if (menu && menu->property("opened").toBool()) {
            click(mute_item);
            VerifyContext::settle(50);
        }
        check(muted(0) && heard() < 1e-3F);
        click(ctx.named(name));
        ctx.type_key(Qt::Key_M, QStringLiteral("m"));
        layout();
        check(song.selectedTrack() == 0 && !muted(0) && muted(1));
        check(pattern.selectedStep() == cursor && heard() > 0.05F);
    }
    c.togglePlayback();
    (void)ctx.pump();
    ctx.reached("track names in the step grid, tracker, mixer and launcher share M and the track menu");

    // ------------------------------- S solos, A arms, the arrows walk
    {
        check(window->setProperty("view", "ALL"));
        {
            // Both tracks playing the same notes, so either alone is heard.
            const auto synth = song.song().tracks.at(0).instrument;
            auto session = two_tracks();
            session.clips.push_back({1, 0, 0, 8});
            for (auto& track : session.tracks) track.instrument = synth;
            song.replace(std::move(session));
            c.flushRecompile();
        }
        const auto soloed = [&](int track) { return song.song().tracks.at(static_cast<std::size_t>(track)).mix.solo; };
        const auto armed = [&](int track) { return song.song().tracks.at(static_cast<std::size_t>(track)).input.armed; };
        const auto has_keys = [&] { return view && view->property("headerHasKeys").toBool(); };
        song.selectTrack(1);
        pattern.selectStep(2);
        layout();
        c.seekToBar(0);
        c.togglePlayback();
        check(heard() > 0.05F);
        // The second track is heard on its own: with the first muted, it still sounds.
        song.toggleMute(0);
        check(heard() > 0.05F);
        song.toggleMute(0);

        const int rebuilds = c.rebuildCount();
        const int cursor = pattern.selectedStep();
        click(header(0));
        ctx.type_key(Qt::Key_S, QStringLiteral("s"));
        layout();
        check(song.selectedTrack() == 0 && soloed(0) && !soloed(1) && has_keys());
        check(heard() > 0.05F);
        // Only the first is heard: muted as well, it leaves silence where the
        // second would still sound.
        song.toggleMute(0);
        const float soloed_and_muted = heard();
        std::cerr << "heard with the first soloed and muted " << soloed_and_muted << '\n';
        check(soloed_and_muted < 1e-3F);
        song.toggleMute(0);
        check(ctx.transport.playing() && c.rebuildCount() == rebuilds);
        ctx.reached("track list: S after a click on a track's name solos it, heard, without a rebuild");

        ctx.type_key(Qt::Key_A, QStringLiteral("a"));
        layout();
        check(armed(0) && has_keys());
        auto* const arm = ctx.named(QStringLiteral("arm0"));
        check(arm != nullptr && arm->property("on").toBool());
        if (ctx.parser.isSet("screenshot")) {
            const QString path = ctx.parser.value("screenshot");
            VerifyContext::settle(120);
            check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-solo-arm.png")));
        }
        ctx.type_key(Qt::Key_A, QStringLiteral("a"));
        ctx.type_key(Qt::Key_S, QStringLiteral("s"));
        layout();
        check(!armed(0) && !soloed(0) && pattern.selectedStep() == cursor);
        ctx.reached("track list: A arms the track whose name was clicked, and again disarms it");

        // Down walks to the next track and keeps the keys; the cursor stays put.
        ctx.type_key(Qt::Key_Down, QString());
        layout();
        check(song.selectedTrack() == 1 && has_keys());
        ctx.type_key(Qt::Key_M, QStringLiteral("m"));
        layout();
        check(muted(1) && !muted(0) && pattern.selectedStep() == cursor);
        ctx.type_key(Qt::Key_Down, QString());
        check(song.selectedTrack() == 1 && has_keys());
        ctx.reached("track list: Down walks to the next track and keeps the keys, and M mutes it");

        auto* const rename = window->findChild<QObject*>(QStringLiteral("renamePopup"));
        ctx.type_key(Qt::Key_F2, QString());
        VerifyContext::settle(50);
        layout();
        check(rename && rename->property("opened").toBool() && rename->property("kind").toString() == "TRACK"
              && rename->property("target").toInt() == 1);
        ctx.type_key(Qt::Key_Escape, QString());
        VerifyContext::settle(50);
        layout();
        check(rename && !rename->property("opened").toBool() && song.song().tracks.at(1).name == "QUIET");
        ctx.type_key(Qt::Key_Up, QString());
        layout();
        check(song.selectedTrack() == 0 && pattern.selectedStep() == cursor);
        song.toggleMute(1);
        ctx.reached("track list: F2 renames the track whose name has the keys, and Up walks back");

        // Escape gives the keys back: M is a note again, and nothing is muted.
        ctx.type_key(Qt::Key_Escape, QString());
        layout();
        check(!has_keys());
        ctx.type_key(Qt::Key_M, QStringLiteral("m"));
        layout();
        check(!muted(0) && !muted(1) && pattern.stepKey(cursor) == 59 && pattern.selectedStep() == cursor + 1);
        c.undo();
        pattern.selectStep(cursor);
        layout();
        ctx.reached("track list: Escape gives a track name's keys back to the notes");

        // A tracker cell pressed after the name: S is a note there.
        click(header(0));
        check(has_keys());
        click(ctx.named(QStringLiteral("trackerChannel0-2")));
        check(!has_keys() && pattern.selectedStep() == 2);
        ctx.type_key(Qt::Key_S, QStringLiteral("s"));
        layout();
        check(!soloed(0) && !soloed(1) && pattern.stepKey(2) == 49 && pattern.selectedStep() == 3);
        c.togglePlayback();
        (void)ctx.pump();
        ctx.reached("track list: S is a note after a tracker cell is pressed");
    }

    // ------------------------------------ the bottom edge sizes the lanes
    {
        check(window->setProperty("view", "ALL"));
        while (song.trackCount() < 8) song.addTrack();
        layout();
        auto* frame = ctx.named("arrangement");
        auto* edge = ctx.named("arrangeLanesSizer");
        auto* area = ctx.named("arrangeLanesSizeArea");
        auto* lanes = ctx.named("arrangeScroll");
        check(frame && VerifyContext::usable(edge, 200, 5) && area && lanes);
        if (frame && edge && area && lanes) {
            // The pointer over it reaches the edge, whose cursor is the up-and-down arrows (offscreen
            // the window's own cursor is not moved by a synthetic hover, for any edge).
            ctx.mouse_at(edge, centre(edge), QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
            layout();
            check(area->property("containsMouse").toBool() && area->cursor().shape() == Qt::SizeVerCursor);
            const double full = frame->height();
            check(full >= 8 * 24 && !lanes->property("tallerThanView").toBool());
            const auto drag_y = [&](double dy) {
                auto* scene = window->contentItem();
                const QPointF from = edge->mapToScene(centre(edge));
                ctx.mouse_at(scene, from, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
                for (int step = 1; step <= 10; ++step) {
                    ctx.mouse_at(scene, from + QPointF(0, dy * step / 10.0), QEvent::MouseMove, Qt::NoButton,
                                 Qt::LeftButton);
                    layout();
                }
                ctx.mouse_at(scene, from + QPointF(0, dy), QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
                layout();
            };
            drag_y(-96);
            std::cerr << "lanes " << full << " -> " << frame->height() << '\n';
            if (std::abs(frame->height() - (full - 96)) > 1.0)
                std::cerr << "REGRESSION: the arrangement's bottom edge did not size its lanes\n";
            check(std::abs(frame->height() - (full - 96)) <= 1.0);
            check(std::abs(c.uiSettings().value("ui/arrangeHeight").toDouble() - (full - 96)) <= 1.0);
            // Shorter than its lanes, the wheel scrolls the last lane into view.
            check(lanes->property("tallerThanView").toBool());
            auto* last = header(song.trackCount() - 1);
            check(last != nullptr);
            const auto inside = [&] {
                if (last == nullptr) return false;
                const double top = last->mapToItem(lanes, QPointF(0, 0)).y();
                return top >= -0.5 && top + last->height() <= lanes->height() + 0.5;
            };
            check(!inside());
            {
                const QPointF at = lanes->mapToScene(QPointF(lanes->width() / 2, lanes->height() / 2));
                QWheelEvent wheel(at, window->mapToGlobal(at), QPoint(), QPoint(0, -480), Qt::NoButton,
                                  Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(window, &wheel);
                layout();
            }
            check(lanes->property("contentY").toDouble() > 0 && inside());
            // Dragged down past every lane, the lanes are taller: the names and the clips grow
            // with them, and nothing scrolls.
            const int tracks = song.trackCount();
            drag_y(96 + 80);
            std::cerr << "lanes dragged down: " << frame->height() << " header " << (header(0) ? header(0)->height() : -1)
                      << " clip " << (bar(1) ? bar(1)->height() : -1) << '\n';
            if (std::abs(frame->height() - (full + 80)) > 1.0)
                std::cerr << "REGRESSION: dragging the arrangement's edge down did not make the lanes bigger\n";
            check(std::abs(frame->height() - (full + 80)) <= 1.0);
            check(header(0) && std::abs(header(0)->height() - (22 + 80.0 / tracks)) <= 1.0);
            check(bar(1) && std::abs(bar(1)->height() - header(0)->height()) <= 1.0);
            check(!lanes->property("tallerThanView").toBool() && lanes->property("contentY").toDouble() == 0);
            check(std::abs(c.uiSettings().value("ui/arrangeHeight").toDouble() - (full + 80)) <= 1.0);
            check(inside());
            if (ctx.parser.isSet("screenshot")) {
                const QString path = ctx.parser.value("screenshot");
                check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-lanes-tall.png")));
            }
            // Far down, the lanes stop at 96 px each.
            drag_y(3000);
            check(header(0) && std::abs(header(0)->height() - 96) <= 1.0);
            // That tall, the edge is under the window's bottom: the column is scrolled to it, as
            // it would be by hand.
            auto* column = ctx.named("editorScroll");
            if (column != nullptr) {
                const double below = edge->mapToItem(column, QPointF(0, edge->height())).y() - column->height();
                if (below > 0)
                    column->setProperty("contentY", column->property("contentY").toDouble() + below + 20);
                layout();
            }
            const QPointF middle = centre(edge);
            ctx.mouse_at(edge, middle, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
            ctx.mouse_at(edge, middle, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
            ctx.mouse_at(edge, middle, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
            ctx.mouse_at(edge, middle, QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton);
            ctx.mouse_at(edge, middle, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
            layout();
            check(std::abs(frame->height() - full) <= 0.5 && !c.uiSettings().contains("ui/arrangeHeight"));
            check(header(0) && std::abs(header(0)->height() - 22) <= 0.5);
            if (column != nullptr) column->setProperty("contentY", 0.0);
            layout();
            drag_y(-96);
            if (ctx.parser.isSet("screenshot")) {
                const QString path = ctx.parser.value("screenshot");
                check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-lanes.png")));
            }
        }
    }
    ctx.reached("track list: the arrangement's bottom edge makes its lanes shorter, scrolled, or taller");

    ctx.finish("track list sized by its edge, muted by M and by its menu");
}

[[maybe_unused]] const bool registered = register_scenario("track_list", run_track_list);

} // namespace
} // namespace blokkily::verify
