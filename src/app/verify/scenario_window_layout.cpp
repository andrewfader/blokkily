// features/window_layout.feature, run by bdd_window_layout with --auto-hide
// (the side bars as they ship): the bars tuck away at 1280 px and come out
// when the pointer rests on their strip, stay while used, and go when not;
// keys and the tour bring them out; a wide window docks them only when
// DOCK · WHEN WIDE is on, and auto-hide off docks one; the editors' panels
// move by their grips and the keyboard is sized by the gap under it; a bar
// widens by its inner edge; RESET puts it all back.
// Everything is driven through pointer and key events at the real window.
#include "verify/harness.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>

#include <cmath>
#include <functional>
#include <iostream>
#include <source_location>

namespace blokkily::verify {
namespace {

void run_window_layout(VerifyContext& ctx) {
    auto& c = ctx.controller;
    auto* const window = ctx.window;
    const auto check = [&](bool ok, std::source_location loc = std::source_location::current()) {
        if (!ok) std::cerr << "window layout failed at " << loc.line() << '\n';
        ctx.check(ok);
    };
    const auto layout = [&] { QCoreApplication::processEvents(); (void)window->grabWindow(); };
    const auto settle = [&](int ms) { VerifyContext::settle(ms); layout(); };
    // Waiting for something that is to happen: up to `ms`, so a slow runner is not failed by a
    // fixed pause (macOS arm64 missed a 450 ms reveal). What must stay, or must not happen, keeps
    // its fixed pause.
    const auto settle_until = [&](const std::function<bool()>& ready, int ms) {
        QElapsedTimer clock;
        clock.start();
        // Only the event loop between looks: laying out again would move the pointer's item under
        // it and restart the bar's resting timer.
        while (!ready() && clock.elapsed() < ms) VerifyContext::settle(20);
        layout();
        return ready();
    };
    const auto centre = [](QQuickItem* item) {
        return item ? QPointF(item->width() / 2, item->height() / 2) : QPointF();
    };
    // The pointer moves to the middle of `item`, no button held.
    const auto hover = [&](QQuickItem* item) {
        ctx.mouse_at(item, centre(item), QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        layout();
    };
    // Presses at the middle of `item`, moves by `delta` in steps, lets go.
    // The points are fixed in the window when the press lands: the handle
    // dragged moves with what it sizes.
    const auto drag = [&](QQuickItem* item, QPointF delta) {
        if (item == nullptr) return;
        auto* scene = window->contentItem();
        const QPointF from = item->mapToScene(centre(item));
        ctx.mouse_at(scene, from, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        for (int step = 1; step <= 10; ++step) {
            ctx.mouse_at(scene, from + delta * (step / 10.0), QEvent::MouseMove, Qt::NoButton,
                         Qt::LeftButton);
            layout();
        }
        ctx.mouse_at(scene, from + delta, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        layout();
    };
    const auto click = [&](const char* name) {
        auto* item = ctx.named(QString::fromLatin1(name));
        if (item == nullptr || !item->isVisible()) return false;
        ctx.click_at(item, centre(item), Qt::LeftButton);
        layout();
        return true;
    };
    const auto flag = [](QQuickItem* item, const char* name) {
        return item != nullptr && item->property(name).toBool();
    };
    const auto scene_x = [](QQuickItem* item) { return item ? item->mapToScene({0, 0}).x() : -1.0; };

    check(c.verifyClap(ctx.parser.value("clap-fixture")));
    check(window->setProperty("view", "ALL"));
    settle(50);
    auto* rail = ctx.named("rail");
    auto* mixer = ctx.named("mixer");
    auto* rail_panel = ctx.named("railDrawer");
    auto* mixer_panel = ctx.named("mixerDrawer");
    auto* rail_strip = ctx.named("railStrip");
    auto* mixer_strip = ctx.named("mixerStrip");
    auto* editors = ctx.named("editorArea");
    check(rail && mixer && rail_panel && mixer_panel && rail_strip && mixer_strip && editors);
    if (!(rail && mixer && rail_panel && mixer_panel && rail_strip && mixer_strip && editors)) {
        ctx.finish("the window's bars were not found");
        return;
    }

    // ------------------------------------------------ tucked away at first
    check(!flag(rail, "docked") && !flag(mixer, "docked"));
    check(!rail_panel->isVisible() && !mixer_panel->isVisible());
    check(rail->width() == 14 && mixer->width() == 14 && rail_strip->isVisible() && mixer_strip->isVisible());
    const double editors_x = scene_x(editors);
    std::cerr << "editors " << editors_x << " +" << editors->width() << '\n';
    check(editors_x == 14 && editors->width() == 1280 - 28);
    ctx.reached("window layout: the bars are strips at 1280 px, the editors have the room");

    // ------------------------------------ resting on the edge brings it out
    hover(rail_strip);
    // Out, and done sliding in.
    check(settle_until([&] {
        return flag(rail, "revealed") && rail_panel->isVisible() && VerifyContext::usable(rail_panel, 200, 600) &&
               std::abs(scene_x(rail_panel)) < 0.5;
    }, 3000));
    check(VerifyContext::usable(ctx.named("instrumentPanel"), 180, 200));
    // Over the editors, not moving them.
    check(scene_x(editors) == editors_x && editors->width() == 1280 - 28);
    if (ctx.parser.isSet("screenshot")) {
        QString path = ctx.parser.value("screenshot");
        check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-rail.png")));
    }
    hover(rail_panel);
    settle(900);
    check(flag(rail, "revealed"));
    // Typing a search holds it out with the pointer gone.
    check(click("pluginFilter"));
    auto* filter = ctx.named("pluginFilter");
    check(filter && filter->hasActiveFocus());
    hover(editors);
    settle(900);
    check(flag(rail, "revealed") && rail->property("revealed").toBool());
    ctx.reached("window layout: the left bar is out while pointed at and while its search is typed in");
    // Escape hands the keyboard back; with nothing to hold it, it goes.
    ctx.type_key(Qt::Key_Escape, QString());
    check(settle_until([&] { return !flag(rail, "revealed") && !rail_panel->isVisible(); }, 3000));
    // Passing over the strip on the way somewhere does not bring it out.
    hover(rail_strip);
    VerifyContext::settle(60);
    hover(editors);
    settle(450);
    check(!flag(rail, "revealed"));
    ctx.reached("window layout: leaving sends it back, and passing over does not bring it out");

    // ------------------------------------------ keys and the tour bring them
    ctx.chord_key(Qt::Key_BracketRight, Qt::ControlModifier);
    check(settle_until([&] {
        return flag(mixer, "revealed") && VerifyContext::usable(mixer_panel, 200, 600) &&
               std::abs(scene_x(mixer_panel) + mixer_panel->width() - 1280) < 0.5;
    }, 3000));
    hover(mixer_panel);
    hover(editors);
    check(settle_until([&] { return !flag(mixer, "revealed"); }, 3000));
    ctx.chord_key(Qt::Key_F, Qt::ControlModifier);
    check(settle_until([&] { return flag(rail, "revealed") && filter && filter->hasActiveFocus(); }, 3000));
    ctx.type_key(Qt::Key_Escape, QString());
    check(settle_until([&] { return !flag(rail, "revealed"); }, 3000));
    auto* tutorial = ctx.named("tutorial");
    check(tutorial != nullptr);
    if (tutorial) QMetaObject::invokeMethod(tutorial, "start");
    check(settle_until([&] { return flag(rail, "revealed") && flag(mixer, "revealed"); }, 3000));
    if (tutorial) QMetaObject::invokeMethod(tutorial, "finish");
    check(settle_until([&] { return !flag(rail, "revealed") && !flag(mixer, "revealed"); }, 3000));
    ctx.reached("window layout: Ctrl+], Ctrl+F and the tour bring the bars out");

    // ---------------------------- room docks the bars only when asked to
    window->resize(1700, 1080);
    settle(100);
    // As it ships, a wide window still tucks them away.
    check(!flag(rail, "docked") && !flag(mixer, "docked"));
    check(rail->width() == 14 && mixer->width() == 14 && rail_strip->isVisible() && mixer_strip->isVisible());
    check(scene_x(editors) == 14 && editors->width() == 1700 - 28);
    check(click("viewSETTINGS"));
    check(click("dockWhenRoomy"));
    check(c.uiSettings().value("ui/dockWhenRoomy").toBool() == true);
    check(click("viewALL"));
    settle(50);
    check(flag(rail, "docked") && flag(mixer, "docked"));
    std::cerr << "wide editors " << scene_x(editors) << " +" << editors->width() << '\n';
    check(scene_x(editors) == 232 && editors->width() == 1700 - 232 - 250);
    window->resize(1280, 1080);
    settle(100);
    check(!flag(rail, "docked") && !flag(mixer, "docked"));
    check(click("viewSETTINGS"));
    check(click("autoHideRail"));
    check(flag(rail, "docked") && !flag(mixer, "docked") && rail->width() == 232);
    check(scene_x(editors) == 232);
    check(c.uiSettings().value("ui/autoHideRail").toBool() == false);
    check(click("viewALL"));
    ctx.reached("window layout: a wide window docks the bars when asked, and auto-hide off docks one");

    // ---------------------------------------------------- panels move
    auto* arrangement = ctx.named("arrangementView");
    auto* keyboard = ctx.named("keyboardPanel");
    auto* grip = ctx.named("grip_keyboard");
    check(arrangement && keyboard && grip && grip->isVisible());
    check(VerifyContext::usable(grip, 8, 16));
    if (arrangement && keyboard && grip) {
        check(keyboard->y() > arrangement->y());
        // Into view, then up to the arrangement's top.
        auto* scroll = ctx.named("editorScroll");
        if (scroll) scroll->setProperty("contentY", std::max(0.0, keyboard->y() - 200));
        layout();
        const QPointF target = grip->mapFromItem(arrangement, QPointF(0, 4));
        drag(grip, QPointF(0, target.y() - grip->height() / 2));
        if (scroll) scroll->setProperty("contentY", 0);
        settle(50);
        std::cerr << "order: " << c.uiSettings().value("ui/editorOrder").toString().toStdString()
                  << " keyboard y " << keyboard->y() << " arrangement y " << arrangement->y() << '\n';
        check(c.uiSettings().value("ui/editorOrder").toString().startsWith("keyboard,arrangement"));
        check(keyboard->y() < arrangement->y());
    }
    ctx.reached("window layout: the keyboard's grip moves it above the arrangement");

    // ---------------------------------------------------- the keyboard sizes
    auto* sizer = ctx.named("sizer_keyboard");
    check(sizer && sizer->isVisible() && VerifyContext::usable(sizer, 200, 8));
    if (keyboard && sizer) {
        const double natural = keyboard->height();
        drag(sizer, QPointF(0, 60));
        settle(50);
        std::cerr << "keyboard " << natural << " -> " << keyboard->height() << '\n';
        check(std::abs(keyboard->height() - (natural + 60)) <= 2.0);
        check(std::abs(c.uiSettings().value("ui/keyboardHeight").toDouble() - (natural + 60)) <= 2.0);
        // A double-click gives back the height its keys want.
        ctx.click_at(sizer, centre(sizer), Qt::LeftButton);
        ctx.mouse_at(sizer, centre(sizer), QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        ctx.mouse_at(sizer, centre(sizer), QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton);
        ctx.mouse_at(sizer, centre(sizer), QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
        settle(50);
        check(std::abs(keyboard->height() - natural) <= 0.5);
        check(!c.uiSettings().contains("ui/keyboardHeight"));
    }
    ctx.reached("window layout: the gap under the keyboard sizes it, a double-click resets it");

    // ----------------------------- the editors' own areas move and size
    {
        auto* editors = ctx.named("stepEditors");
        auto* grid_section = ctx.named("gridSection");
        auto* split = ctx.named("editorSplit");
        auto* grid_grip = ctx.named("grip_grid");
        auto* grid_sizer = ctx.named("sizer_grid");
        auto* scroll = ctx.named("editorScroll");
        if (scroll && editors) {
            // Within the column's range, or the Flickable bounces back under the drag.
            const double most = std::max(0.0, scroll->property("contentHeight").toDouble() - scroll->height());
            scroll->setProperty("contentY", std::max(0.0, std::min(most, editors->y() - 10)));
        }
        settle(50);
        layout();
        if (editors && grid_section && split)
            std::cerr << "editors " << editors->y() << " h " << editors->height() << " grid h " << grid_section->height()
                      << " split h " << split->height() << " scroll y " << (scroll ? scroll->property("contentY").toDouble() : -1) << '\n';
        check(editors && grid_section && split && grid_grip && grid_grip->isVisible() &&
              grid_sizer && grid_sizer->isVisible());
        check(VerifyContext::usable(grid_grip, 8, 16) && VerifyContext::usable(grid_sizer, 200, 8));
        // The track list in the step grid sizes alone, by the edge under it.
        {
            while (ctx.song.trackCount() < 6) ctx.song.addTrack();
            settle(50);
            auto* box = ctx.named("stemRackBox");
            auto* rack_sizer = ctx.named("stemRackSizer");
            auto* rack_area = ctx.named("stemRackSizeArea");
            auto* detail = ctx.named("stepGrid");
            check(box && rack_sizer && rack_area && detail && grid_section);
            check(VerifyContext::usable(rack_sizer, 200, 8));
            if (box && rack_sizer && rack_area && detail && grid_section) {
                // The pointer over the edge reaches its area, whose cursor is the up-and-down
                // arrows. (Offscreen, the window's own cursor is not updated by a synthetic hover,
                // for any sizer, so the item that sets it is what is checked.)
                hover(rack_sizer);
                check(rack_area->property("containsMouse").toBool());
                check(rack_area->cursor().shape() == Qt::SizeVerCursor);
                const double full = box->height();
                const double section = grid_section->height();
                const double detail_h = detail->height();
                const double rows_h = box->property("contentHeight").toDouble();
                std::cerr << "track list " << full << " of " << rows_h << " section " << section << '\n';
                check(full >= 6 * 16 && std::abs(full - rows_h) <= 0.5);
                drag(rack_sizer, QPointF(0, -50));
                settle(50);
                std::cerr << "track list dragged up: " << box->height() << " section " << grid_section->height()
                          << " detail " << detail->height() << '\n';
                if (std::abs(box->height() - (full - 50)) > 2.0)
                    std::cerr << "REGRESSION: the edge under the track list did not size it\n";
                check(std::abs(box->height() - (full - 50)) <= 2.0);
                // Only the list: the detailed grid keeps its height, the section gives up the rest.
                check(std::abs(detail->height() - detail_h) <= 1.0);
                check(std::abs(grid_section->height() - (section - 50)) <= 2.0);
                check(std::abs(c.uiSettings().value("ui/stemRackHeight").toDouble() - (full - 50)) <= 2.0);
                if (ctx.parser.isSet("screenshot")) {
                    const QString path = ctx.parser.value("screenshot");
                    check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-rack.png")));
                }
                // Shorter than its rows, it scrolls to the last of them.
                check(box->property("interactive").toBool());
                box->setProperty("contentY", rows_h - box->height());
                layout();
                auto* last = ctx.named(QStringLiteral("stemRow%1").arg(ctx.song.trackCount() - 1));
                check(last != nullptr && last->mapToItem(box, QPointF(0, 0)).y() >= -0.5 &&
                      last->mapToItem(box, QPointF(0, last->height())).y() <= box->height() + 0.5);
                box->setProperty("contentY", 0);
                // Dragged down past its rows, the list is bigger: every row is taller, nothing
                // scrolls, and the detailed grid still keeps its height.
                const int rows = ctx.song.trackCount();
                auto* first = ctx.named(QStringLiteral("stemRow0"));
                drag(rack_sizer, QPointF(0, 50 + 60));
                settle(50);
                std::cerr << "track list dragged down: " << box->height() << " row " << (first ? first->height() : -1)
                          << " detail " << detail->height() << '\n';
                if (std::abs(box->height() - (full + 60)) > 2.0)
                    std::cerr << "REGRESSION: dragging the track list's edge down did not make it bigger\n";
                check(std::abs(box->height() - (full + 60)) <= 2.0);
                check(first != nullptr && std::abs(first->height() - (16 + 60.0 / rows)) <= 1.0);
                check(!box->property("interactive").toBool());
                check(std::abs(detail->height() - detail_h) <= 1.0);
                check(std::abs(c.uiSettings().value("ui/stemRackHeight").toDouble() - (full + 60)) <= 2.0);
                if (ctx.parser.isSet("screenshot")) {
                    const QString path = ctx.parser.value("screenshot");
                    check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-rack-tall.png")));
                }
                // Far down, the rows stop at 48 px each.
                drag(rack_sizer, QPointF(0, 1000));
                settle(50);
                check(first != nullptr && std::abs(first->height() - 48) <= 1.0);
                check(std::abs(box->height() - (full + rows * 32)) <= 2.0);
                // A double-click gives back 16 px rows, every one shown.
                const QPointF mid = centre(rack_sizer);
                ctx.click_at(rack_sizer, mid, Qt::LeftButton);
                ctx.mouse_at(rack_sizer, mid, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
                ctx.mouse_at(rack_sizer, mid, QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton);
                ctx.mouse_at(rack_sizer, mid, QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
                settle(50);
                check(std::abs(box->height() - full) <= 0.5 && !c.uiSettings().contains("ui/stemRackHeight"));
                check(first != nullptr && std::abs(first->height() - 16) <= 0.5);
            }
            ctx.reached("window layout: the edge under the step grid's track list makes the list alone shorter or bigger");
        }
        if (grid_section && split && grid_grip && grid_sizer) {
            check(grid_section->y() < split->y());
            const double natural = grid_section->height();
            drag(grid_sizer, QPointF(0, 60));
            settle(50);
            std::cerr << "step grid " << natural << " -> " << grid_section->height() << " picked "
                      << c.uiSettings().value("ui/gridHeight").toDouble() << " editors h " << editors->height()
                      << " split h " << split->height() << " scroll y " << (scroll ? scroll->property("contentY").toDouble() : -1) << '\n';
            if (std::abs(grid_section->height() - (natural + 60)) > 2.0)
                std::cerr << "REGRESSION: the gap under the step grid did not size it\n";
            check(std::abs(grid_section->height() - (natural + 60)) <= 2.0);
            check(std::abs(c.uiSettings().value("ui/gridHeight").toDouble() - (natural + 60)) <= 2.0);
            // Its grip drags it under the tracker and the roll.
            const QPointF target = grid_grip->mapFromItem(split, QPointF(0, split->height() - 4));
            drag(grid_grip, QPointF(0, target.y() - grid_grip->height() / 2));
            settle(50);
            std::cerr << "editor order: " << c.uiSettings().value("ui/stepEditorOrder").toString().toStdString()
                      << " grid y " << grid_section->y() << " split y " << split->y() << '\n';
            check(c.uiSettings().value("ui/stepEditorOrder").toString() == "split,grid");
            check(grid_section->y() > split->y());
            // Moved under the tracker and roll, the step grid is still sized:
            // by the gap above it now, which dragging down shrinks it by.
            layout();
            // The dock lays its handles out anew for the new order: the gap
            // is a new item.
            grid_sizer = ctx.named("sizer_grid");
            check(grid_sizer != nullptr);
            if (grid_sizer == nullptr) return;
            const double sized = grid_section->height();
            check(grid_sizer->isVisible() && grid_sizer->y() + grid_sizer->height() <= grid_section->y() + 0.5);
            drag(grid_sizer, QPointF(0, 40));
            settle(50);
            std::cerr << "step grid moved last: " << sized << " -> " << grid_section->height() << '\n';
            if (std::abs(grid_section->height() - (sized - 40)) > 2.0)
                std::cerr << "REGRESSION: the step grid cannot be sized after it was moved\n";
            check(std::abs(grid_section->height() - (sized - 40)) <= 2.0);
            check(std::abs(c.uiSettings().value("ui/gridHeight").toDouble() - (sized - 40)) <= 2.0);
        }
        if (scroll) scroll->setProperty("contentY", 0);
        layout();
    }
    ctx.reached("window layout: the step grid's gap sizes it and its grip moves it under the tracker and roll");

    // ------------------------------------------------- a bar widens
    check(click("viewSETTINGS"));
    check(click("autoHideMixer"));
    check(flag(mixer, "docked") && mixer->width() == 250);
    auto* resizer = ctx.named("mixerResizer");
    check(resizer && resizer->isVisible());
    drag(resizer, QPointF(-50, 0));
    settle(50);
    std::cerr << "mixer " << mixer->width() << '\n';
    check(mixer->width() == 300 && c.uiSettings().value("ui/mixerWidth").toInt() == 300);
    check(VerifyContext::usable(ctx.named("mixerPanel"), 290, 600));
    ctx.reached("window layout: the mixer's inner edge widens it, remembered");

    // --------------------------------------------- the keys, listed
    {
        auto* sheet = window->findChild<QObject*>("keysSheet");
        check(sheet != nullptr && !sheet->property("opened").toBool());
        ctx.chord_key(Qt::Key_Slash, Qt::ControlModifier);
        settle(300);
        check(sheet && sheet->property("opened").toBool());
        auto* content = sheet ? sheet->property("contentItem").value<QQuickItem*>() : nullptr;
        check(VerifyContext::usable(content, 400, 300));
        // It names a key and what it does, readable in full.
        bool named = false;
        const std::function<void(QQuickItem*)> look = [&](QQuickItem* item) {
            if (item == nullptr) return;
            if (item->property("text").toString() == "Ctrl+M" && item->isVisible() && item->width() > 20) named = true;
            for (auto* child : item->childItems()) look(child);
        };
        look(content);
        check(named);
        if (ctx.parser.isSet("screenshot")) {
            QString path = ctx.parser.value("screenshot");
            check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-keys.png")));
        }
        ctx.type_key(Qt::Key_Escape, QString());
        settle(300);
        check(sheet && !sheet->property("opened").toBool());
        check(click("keysButton"));
        settle(300);
        check(sheet && sheet->property("opened").toBool() && flag(ctx.named("keysButton"), "on"));
        ctx.chord_key(Qt::Key_Slash, Qt::ControlModifier);
        settle(300);
        check(sheet && !sheet->property("opened").toBool());
    }
    ctx.reached("window layout: Ctrl+/ and the ? list the keys");

    // ------------------------------------------------------- reset
    // SETTINGS opens where the editors were, below the keyboard moved to
    // the top: RESET is scrolled to, as it would be by hand.
    if (auto* scroll = ctx.named("editorScroll"), *reset = ctx.named("resetLayout"); scroll && reset) {
        const double below = reset->mapToItem(scroll, QPointF(0, reset->height())).y() - scroll->height();
        if (below > 0) scroll->setProperty("contentY", scroll->property("contentY").toDouble() + below + 8);
        layout();
    }
    // The note effects' picker and knobs are on the page, big enough to use.
    check(VerifyContext::usable(ctx.named("fxStylePicker"), 50, 18));
    check(VerifyContext::usable(ctx.named("beatPulseChip"), 40, 18));
    for (const char* knob : {"fxIntensity", "fxSize", "fxDecay"}) {
        auto* dial = ctx.named(QString::fromLatin1(knob));
        if (dial != nullptr)
            std::cerr << knob << ' ' << dial->width() << 'x' << dial->height() << " visible " << dial->isVisible() << '\n';
        check(VerifyContext::usable(dial, 60, 24));
    }
    check(click("resetLayout"));
    settle(50);
    check(!c.uiSettings().contains("ui/stepEditorOrder") && !c.uiSettings().contains("ui/gridHeight"));
    check(click("viewALL"));
    settle(50);
    // Only the language the gate reads the window in is left: RESET is the
    // layout's, not the language's.
    check(c.uiSettings().keys() == QStringList{QStringLiteral("ui/language")});
    check(!flag(rail, "docked") && !flag(mixer, "docked"));
    check(mixer->property("storedWidth").toDouble() == 250);
    check(arrangement && keyboard && keyboard->y() > arrangement->y());
    ctx.reached("window layout: RESET puts the panels and the bars back");

    check(ctx.save_screenshot());
    ctx.finish("auto-hiding bars, movable and sizable panels");
}

[[maybe_unused]] const bool registered = register_scenario("window_layout", run_window_layout);

} // namespace
} // namespace blokkily::verify
