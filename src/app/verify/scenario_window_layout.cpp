// features/window_layout.feature, run by bdd_window_layout with --auto-hide
// (the side bars as they ship): the bars tuck away at 1280 px and come out
// when the pointer rests on their strip, stay while used, and go when not;
// keys and the tour bring them out; a wide window docks them only when
// DOCK · WHEN WIDE is on, and auto-hide off docks one; the editors' panels
// move by their grips; the arrangement, the editors, the keyboard and the
// step grid's track rows are sized by the gaps under them; STEP shows the
// grid with the arrangement and the keyboard; a bar widens by its inner
// edge; RESET puts it all back.
// Everything is driven through pointer and key events at the real window.
#include "verify/harness.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>

#include <algorithm>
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

    // ------------------- every stacked panel sizes, and its gap says so
    {
        auto* scroll = ctx.named("editorScroll");
        // Scrolls the column so `item` is in the middle of it, as far as it goes.
        const auto show = [&](QQuickItem* item) {
            if (!scroll || !item) return;
            layout();
            const double most = std::max(0.0, scroll->property("contentHeight").toDouble() - scroll->height());
            const double at = item->mapToItem(scroll, QPointF(0, 0)).y() + scroll->property("contentY").toDouble();
            scroll->setProperty("contentY", std::clamp(at - scroll->height() / 2, 0.0, most));
            settle(50);
        };
        // The cursor a gap shows: its pointer area's, once the pointer is over
        // it and nothing above it has taken the hover.
        const auto cursor_over = [&](QQuickItem* item) {
            hover(item);
            QQuickItem* area = item->property("containsMouse").isValid() ? item : nullptr;
            for (auto* child : item->childItems())
                if (area == nullptr && child->property("containsMouse").isValid()) area = child;
            if (area == nullptr || !area->property("containsMouse").toBool()) return Qt::ForbiddenCursor;
            return area->cursor().shape();
        };
        const auto double_click = [&](QQuickItem* item) {
            ctx.click_at(item, centre(item), Qt::LeftButton);
            ctx.mouse_at(item, centre(item), QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
            ctx.mouse_at(item, centre(item), QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton);
            ctx.mouse_at(item, centre(item), QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
            settle(50);
        };
        auto* section = ctx.named("gridSection");
        auto* grid = ctx.named("stepGrid");
        auto* step_editors = ctx.named("stepEditors");
        check(section && grid && step_editors);
        if (!(section && grid && step_editors)) return;

        // A song of many tracks, with the step grid sized as it was above:
        // every track's row is on screen and the grid under them is still
        // one that can be used, not squeezed out by the rows.
        while (ctx.song.trackCount() < 12) c.addTrack();
        settle(100);
        show(section);
        const int rows = ctx.song.trackCount();
        const auto last_row = [&] { return ctx.named(QStringLiteral("stemRow%1").arg(rows - 1)); };
        const auto rows_clear_of_grid = [&] {
            auto* row = last_row();
            return row && row->isVisible() &&
                   row->mapToItem(section, QPointF(0, row->height())).y() <= grid->y() + 0.5 &&
                   grid->y() + grid->height() <= section->height() + 0.5;
        };
        std::cerr << "rack of " << rows << ": section h " << section->height() << " grid y " << grid->y() << " h "
                  << grid->height() << '\n';
        if (!rows_clear_of_grid() || !VerifyContext::usable(grid, 200, 40))
            std::cerr << "REGRESSION: a sized step grid loses its rows or its grid to a song of many tracks\n";
        check(rows_clear_of_grid());
        check(VerifyContext::usable(grid, 200, 40));

        // The gap between the tracks' rows and the grid makes the rows taller.
        auto* rack_sizer = ctx.named("sizer_rack");
        auto* row0 = ctx.named("stemRow0");
        check(rack_sizer && rack_sizer->isVisible() && VerifyContext::usable(rack_sizer, 200, 5) && row0);
        if (rack_sizer && row0) {
            const double natural = row0->height();
            check(cursor_over(rack_sizer) == Qt::SizeVerCursor);
            drag(rack_sizer, QPointF(0, rows * 8.0));
            settle(50);
            std::cerr << "stem rows " << natural << " -> " << row0->height() << '\n';
            check(std::abs(row0->height() - (natural + 8)) <= 1.0);
            check(std::abs(c.uiSettings().value("ui/stemRowHeight").toDouble() - (natural + 8)) <= 1.0);
            check(rows_clear_of_grid() && VerifyContext::usable(grid, 200, 40));
            if (ctx.parser.isSet("screenshot")) {
                QString path = ctx.parser.value("screenshot");
                check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-rows.png")));
            }
            show(rack_sizer);
            double_click(rack_sizer);
            check(std::abs(row0->height() - natural) <= 0.5 && !c.uiSettings().contains("ui/stemRowHeight"));
        }
        ctx.reached("window layout: the gap under the tracks' rows makes them taller");

        // The gap under the editors sizes them as a whole.
        auto* editors_sizer = ctx.named("sizer_editors");
        check(editors_sizer && editors_sizer->isVisible() && VerifyContext::usable(editors_sizer, 200, 8));
        if (editors_sizer) {
            show(editors_sizer);
            const double filled = step_editors->height();
            check(cursor_over(editors_sizer) == Qt::SizeVerCursor);
            drag(editors_sizer, QPointF(0, 60));
            settle(50);
            std::cerr << "editors " << filled << " -> " << step_editors->height() << '\n';
            check(std::abs(step_editors->height() - (filled + 60)) <= 2.0);
            check(std::abs(c.uiSettings().value("ui/editorsHeight").toDouble() - (filled + 60)) <= 2.0);
            show(editors_sizer);
            double_click(editors_sizer);
            check(!c.uiSettings().contains("ui/editorsHeight"));
        }
        // The gap under the arrangement makes it shorter, and its tracks scroll.
        auto* arrangement_sizer = ctx.named("sizer_arrangement");
        auto* lanes = ctx.named("arrangeScroll");
        check(arrangement_sizer && arrangement_sizer->isVisible() && lanes && arrangement);
        if (arrangement_sizer && lanes && arrangement) {
            show(arrangement_sizer);
            const double natural = arrangement->height();
            check(lanes->property("contentHeight").toDouble() <= lanes->height() + 0.5);
            check(cursor_over(arrangement_sizer) == Qt::SizeVerCursor);
            drag(arrangement_sizer, QPointF(0, -80));
            settle(50);
            std::cerr << "arrangement " << natural << " -> " << arrangement->height() << " lanes "
                      << lanes->property("contentHeight").toDouble() << " in " << lanes->height() << '\n';
            check(std::abs(arrangement->height() - (natural - 80)) <= 2.0);
            check(std::abs(c.uiSettings().value("ui/arrangementHeight").toDouble() - (natural - 80)) <= 2.0);
            check(lanes->property("contentHeight").toDouble() > lanes->height() + 40);
            show(arrangement_sizer);
            double_click(arrangement_sizer);
            check(std::abs(arrangement->height() - natural) <= 0.5 && !c.uiSettings().contains("ui/arrangementHeight"));
        }
        // The gaps that were there already say what they do, too.
        if (auto* gap = ctx.named("sizer_keyboard")) {
            show(gap);
            check(cursor_over(gap) == Qt::SizeVerCursor);
        }
        if (auto* gap = ctx.named("sizer_grid")) {
            show(gap);
            check(cursor_over(gap) == Qt::SizeVerCursor);
        }
        if (auto* edge = ctx.named("trackListSizer")) {
            show(edge);
            check(cursor_over(edge) == Qt::SizeHorCursor);
        }
        ctx.reached("window layout: the editors and the arrangement size by their gaps, under a sizing cursor");

        // STEP: the step grid without the tracker and the roll, with the
        // arrangement and the keyboard.
        check(click("viewSTEP"));
        settle(100);
        auto* split = ctx.named("editorSplit");
        check(split && !split->isVisible());
        check(section->isVisible() && VerifyContext::usable(section, 400, 100) && VerifyContext::usable(grid, 200, 40));
        check(arrangement && arrangement->isVisible() && VerifyContext::usable(arrangement, 400, 100));
        check(keyboard && keyboard->isVisible() && VerifyContext::usable(keyboard, 400, 140));
        check(rows_clear_of_grid());
        // Sized here, the grid keeps a height of its own for this view.
        editors_sizer = ctx.named("sizer_editors");
        check(editors_sizer && editors_sizer->isVisible());
        if (editors_sizer) {
            show(editors_sizer);
            const double filled = step_editors->height();
            drag(editors_sizer, QPointF(0, 50));
            settle(50);
            std::cerr << "step view editors " << filled << " -> " << step_editors->height() << '\n';
            check(std::abs(step_editors->height() - (filled + 50)) <= 2.0);
            check(std::abs(section->height() - step_editors->height()) <= 0.5);
            check(c.uiSettings().contains("ui/editorsHeightSTEP") && !c.uiSettings().contains("ui/editorsHeight"));
        }
        if (scroll) scroll->setProperty("contentY", 0);
        layout();
        if (ctx.parser.isSet("screenshot")) {
            QString path = ctx.parser.value("screenshot");
            check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-step.png")));
        }
        check(click("viewALL"));
        settle(50);
        check(split && split->isVisible());
        ctx.reached("window layout: STEP shows the step grid, the arrangement and the keyboard");
    }

    // ------------------------------------------------- a bar widens
    check(click("viewSETTINGS"));
    // Under the keyboard and a taller arrangement now: scrolled to, as by hand.
    if (auto* scroll = ctx.named("editorScroll"), *chip = ctx.named("autoHideMixer"); scroll && chip) {
        const double below = chip->mapToItem(scroll, QPointF(0, chip->height())).y() - scroll->height();
        if (below > 0) scroll->setProperty("contentY", scroll->property("contentY").toDouble() + below + 8);
        layout();
    }
    check(click("autoHideMixer"));
    if (auto* scroll = ctx.named("editorScroll")) scroll->setProperty("contentY", 0);
    layout();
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
