// features/window_layout.feature, run by bdd_window_layout with --auto-hide
// (the side bars as they ship): the bars tuck away at 1280 px and come out
// when the pointer rests on their strip, stay while used, and go when not;
// keys and the tour bring them out; a wide window docks them only when
// DOCK · WHEN WIDE is on, and auto-hide off docks one; the editors' panels
// move by their grips and the keyboard is sized by the gap under it; a bar
// widens by its inner edge; RESET puts it all back. Alt and a number pick a
// view, Ctrl+, opens SETTINGS and Ctrl+T adds a track; the keys sheet lists the
// note keys, finds a key by what it does, and is held to the window's live
// Shortcuts and to the guide's key table (features/keys_sheet.feature).
// Everything is driven through pointer and key events at the real window.
#include "verify/harness.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QJSValue>
#include <QKeySequence>
#include <QVariantMap>

#include <cmath>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <set>
#include <source_location>

namespace blokkily::verify {
namespace {

// The keys the window's own Shortcuts answer, in Qt's portable text. A
// standard key answers every binding the platform gives it (Copy is also
// Ctrl+Insert on Linux); `listed` holds the one each Shortcut is known by, the
// first, and `answered` all of them.
struct WindowKeys {
    std::set<QString> listed;
    std::set<QString> answered;
};

QString portable(const QKeySequence& keys) { return keys.toString(QKeySequence::PortableText); }

void add_sequence(WindowKeys& keys, const QVariant& sequence) {
    if (sequence.metaType().id() == QMetaType::QString) {
        const QString text = portable(QKeySequence::fromString(sequence.toString(), QKeySequence::PortableText));
        if (text.isEmpty()) return;
        keys.listed.insert(text);
        keys.answered.insert(text);
        return;
    }
    if (!sequence.isValid() || sequence.toInt() == 0) return;
    const auto bindings = QKeySequence::keyBindings(static_cast<QKeySequence::StandardKey>(sequence.toInt()));
    if (bindings.isEmpty()) return;
    keys.listed.insert(portable(bindings.front()));
    for (const auto& binding : bindings) keys.answered.insert(portable(binding));
}

// The sheet and the history answer their own key again while they are open,
// and the tour keeps keys of its own: those mirror window keys, and are not
// window keys themselves.
bool inside_overlay_mirror(const QObject* object) {
    for (const QObject* up = object->parent(); up != nullptr; up = up->parent())
        if (up->inherits("QQuickPopup") || up->objectName() == QLatin1String("tutorial")) return true;
    return false;
}

WindowKeys collect_window_shortcuts(QQuickWindow* window) {
    WindowKeys keys;
    for (QObject* object : window->findChildren<QObject*>()) {
        if (std::strcmp(object->metaObject()->className(), "QQuickShortcut") != 0 || inside_overlay_mirror(object))
            continue;
        add_sequence(keys, object->property("sequence"));
        for (const QVariant& sequence : object->property("sequences").toList()) add_sequence(keys, sequence);
    }
    return keys;
}

// One row of the keys sheet, as KeysSheet.qml lists it: the keys shown, the
// window keys they stand for, whether they are scoped - answered by the note
// entry or a mode rather than by a window Shortcut - and what they do.
struct SheetRow {
    QString keys;
    QStringList sequences;
    bool scoped = false;
    QString what;
};

std::vector<SheetRow> sheet_rows(const QObject* sheet) {
    std::vector<SheetRow> rows;
    QVariant groups = sheet->property("groups");
    if (groups.canConvert<QJSValue>()) groups = groups.value<QJSValue>().toVariant();
    for (const QVariant& group : groups.toList()) {
        for (const QVariant& entry : group.toMap().value(QStringLiteral("keys")).toList()) {
            const auto row = entry.toMap();
            SheetRow sheet_row{row.value(QStringLiteral("keys")).toString(), {},
                               row.value(QStringLiteral("scoped")).toBool(),
                               row.value(QStringLiteral("what")).toString()};
            for (const QVariant& sequence : row.value(QStringLiteral("sequences")).toList())
                sheet_row.sequences.append(
                    portable(QKeySequence::fromString(sequence.toString(), QKeySequence::PortableText)));
            rows.push_back(sheet_row);
        }
    }
    return rows;
}

// A key table's row: the keys, and what they do.
using KeysLine = std::pair<QString, QString>;

// Every table row under the guide's "## Keyboard shortcuts", up to the next
// section, as its keys and its action; the header rows are left out.
std::set<KeysLine> guide_keyboard_table(const QString& path) {
    QFile guide(path);
    std::set<KeysLine> table;
    if (!guide.open(QIODevice::ReadOnly | QIODevice::Text)) return table;
    bool inside = false;
    for (const QString& line : QString::fromUtf8(guide.readAll()).split(QLatin1Char('\n'))) {
        if (line.startsWith(QLatin1String("## "))) {
            inside = line.trimmed() == QLatin1String("## Keyboard shortcuts");
            continue;
        }
        if (!inside || !line.startsWith(QLatin1Char('|'))) continue;
        const QString keys = line.section(QLatin1Char('|'), 1, 1).trimmed();
        if (keys == QLatin1String("Keys") || keys.startsWith(QLatin1String("---"))) continue;
        table.insert({keys, line.section(QLatin1Char('|'), 2, 2).trimmed()});
    }
    return table;
}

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

    // ------------------------------------------- views from the keyboard
    {
        check(window->setProperty("view", "ALL"));
        settle(50);
        const int notes_before = ctx.pattern.rowCount();
        auto* roll = ctx.named("pianoRollView");
        const double roll_beside_tracker = roll ? roll->width() : 0;
        ctx.chord_key(Qt::Key_4, Qt::AltModifier);
        settle(50);
        check(window->property("view").toString() == "PIANO" && flag(ctx.named("viewPIANO"), "on"));
        // Alone, the roll takes the width the tracker had beside it.
        std::cerr << "piano roll " << roll_beside_tracker << " wide in ALL, at Alt+4 " << (roll ? roll->width() : -1)
                  << 'x' << (roll ? roll->height() : -1) << '\n';
        check(VerifyContext::usable(roll, 600, 200) && roll->width() > roll_beside_tracker + 200);
        check(ctx.pattern.rowCount() == notes_before);
        ctx.chord_key(Qt::Key_7, Qt::AltModifier);
        settle(50);
        check(window->property("view").toString() == "LAUNCH" && VerifyContext::usable(ctx.named("launcherView"), 400, 100));
        // A field with the keyboard keeps Alt and a digit for itself.
        ctx.chord_key(Qt::Key_K, Qt::ControlModifier);
        settle(50);
        auto* prompt = ctx.named("promptField");
        check(prompt && prompt->hasActiveFocus());
        ctx.chord_key(Qt::Key_3, Qt::AltModifier);
        settle(50);
        check(window->property("view").toString() == "LAUNCH");
        ctx.type_key(Qt::Key_Escape, QString());
        settle(50);
        check(prompt && !prompt->hasActiveFocus());
        ctx.chord_key(Qt::Key_Comma, Qt::ControlModifier);
        settle(50);
        check(window->property("view").toString() == "SETTINGS" && flag(ctx.named("viewSETTINGS"), "on"));
        ctx.chord_key(Qt::Key_Comma, Qt::ControlModifier);
        settle(50);
        check(window->property("view").toString() == "LAUNCH");
        ctx.reached("window layout: Alt and a number pick a view, not while a field has the keys, and Ctrl+, opens SETTINGS and goes back");

        // At 1280 px the chips are short; the hint says what each one is.
        auto* launch = ctx.named("viewLAUNCH");
        const QString hint = launch ? launch->property("hint").toString() : QString();
        std::cerr << "LAUNCH chip reads " << (launch ? launch->property("text").toString().toStdString() : "?")
                  << ", its hint " << hint.toStdString() << '\n';
        check(hint.contains("Scene launcher") && hint.contains("Alt+7"));
        ctx.reached("window layout: a view chip's hint names the view in full and its key");

        check(window->setProperty("view", "ALL"));
        settle(50);
        const int tracks = ctx.song.trackCount();
        ctx.chord_key(Qt::Key_T, Qt::ControlModifier);
        settle(50);
        check(ctx.song.trackCount() == tracks + 1 && ctx.song.selectedTrack() == tracks);
        check(ctx.named(QStringLiteral("mixerStrip%1").arg(tracks)) != nullptr);
        c.undo();
        settle(50);
        check(ctx.song.trackCount() == tracks);
        ctx.reached("window layout: Ctrl+T adds a track, selected and in the mixer, and one undo removes it");
    }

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
        // Every label down the sheet, so a row is found by what it reads.
        const auto labels = [&] {
            std::vector<QQuickItem*> found;
            const std::function<void(QQuickItem*)> walk = [&](QQuickItem* item) {
                if (item == nullptr) return;
                if (item->objectName().startsWith(QLatin1String("keysRow"))) found.push_back(item);
                for (auto* child : item->childItems()) walk(child);
            };
            walk(content);
            return found;
        };
        const auto label_reading = [&](const QString& text) -> QQuickItem* {
            for (auto* label : labels())
                if (label->property("text").toString() == text) return label;
            return nullptr;
        };
        // It names a key and what it does, readable in full, the note keys too.
        auto* mute = label_reading(QStringLiteral("Ctrl+M"));
        check(mute && mute->isVisible() && mute->width() > 20);
        for (const QString& row : {QStringLiteral("Z S X D C V G B H N J M"), QStringLiteral("Q 2 W 3 E R 5 T 6 Y 7 U I")}) {
            auto* label = label_reading(row);
            std::cerr << row.toStdString() << ": " << (label ? label->width() : -1) << " px\n";
            check(VerifyContext::reads_whole(label, row));
        }
        auto* search = ctx.named("keysSearch");
        check(search && search->hasActiveFocus() && VerifyContext::usable(search, 200, 20));
        // Taller than the window, it says there is more below: FILE and
        // WINDOW are under the fold, and a bar shows the way to them.
        auto* scroll = ctx.named("keysScroll");
        const bool taller = content && content->property("contentHeight").toDouble() > content->height() + 0.5;
        std::cerr << "keys sheet " << (content ? content->property("contentHeight").toDouble() : -1) << " px of rows in "
                  << (content ? content->height() : -1) << " px\n";
        check(scroll && scroll->isVisible() == taller);
        // The evidence shows the sheet alone: the notice of an earlier step
        // dismissed, and the pointer off the chip whose hint it left up.
        for (const QVariant& notice : c.notices()) c.dismissNotice(notice.toMap().value("id").toInt());
        if (search) ctx.mouse_at(search, {10, 10}, QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        settle(300);
        if (ctx.parser.isSet("screenshot")) {
            QString path = ctx.parser.value("screenshot");
            check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-keys.png")));
        }
        ctx.reached("window layout: Ctrl+/ lists the keys, those that write notes too, with its search ready");

        // A search for what a key does, typed where notes would otherwise be written.
        const QPointF search_at = search ? search->mapToScene({0, 0}) : QPointF{};
        ctx.pattern.selectStep(4);
        const int notes_before = ctx.pattern.rowCount();
        for (const auto& [key, letter] : {std::pair{Qt::Key_S, "s"}, {Qt::Key_O, "o"}, {Qt::Key_L, "l"}, {Qt::Key_O, "o"}})
            ctx.type_key(key, QString::fromLatin1(letter));
        settle(50);
        check(search && search->property("text").toString() == "solo");
        int listed = 0;
        for (auto* label : labels()) {
            if (label->objectName() != QLatin1String("keysRowWhat") || !label->isVisible()) continue;
            ++listed;
            const bool about_solo = label->property("text").toString().contains("solo", Qt::CaseInsensitive);
            if (!about_solo) std::cerr << "listed for solo: " << label->property("text").toString().toStdString() << '\n';
            check(about_solo);
        }
        std::cerr << listed << " rows about solo\n";
        check(listed >= 2);
        // The field stays where the eye is while the rows under it filter.
        settle(50);
        check(search && search->mapToScene({0, 0}) == search_at);
        if (ctx.parser.isSet("screenshot")) {
            QString path = ctx.parser.value("screenshot");
            check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-keys-search.png")));
        }
        check(ctx.pattern.rowCount() == notes_before && ctx.song.selectedTrack() >= 0);
        ctx.type_key(Qt::Key_Escape, QString());
        settle(300);
        check(sheet && !sheet->property("opened").toBool());
        ctx.type_key(Qt::Key_Z, QStringLiteral("z"));
        layout();
        check(ctx.pattern.hasStep(4) && ctx.pattern.selectedStep() == 5);
        c.undo();
        layout();
        ctx.reached("window layout: the sheet finds the solo keys by what they do, and Escape gives the notes back");

        check(click("keysButton"));
        settle(300);
        check(sheet && sheet->property("opened").toBool() && flag(ctx.named("keysButton"), "on"));
        ctx.chord_key(Qt::Key_Slash, Qt::ControlModifier);
        settle(300);
        check(sheet && !sheet->property("opened").toBool());
        ctx.reached("window layout: Ctrl+/ and the ? open and close the sheet");

        // ---------------------------------------- no key goes unlisted
        const WindowKeys live = collect_window_shortcuts(window);
        const auto rows = sheet ? sheet_rows(sheet) : std::vector<SheetRow>{};
        std::set<QString> in_sheet;
        std::set<KeysLine> shown;
        for (const auto& row : rows) {
            shown.insert({row.keys, row.what});
            for (const auto& sequence : row.sequences) in_sheet.insert(sequence);
        }
        std::cerr << live.listed.size() << " window keys, " << rows.size() << " sheet rows\n";
        check(live.listed.size() > 40 && rows.size() > 30);
        for (const auto& key : live.listed) {
            if (in_sheet.contains(key)) continue;
            std::cerr << "the window answers " << key.toStdString() << " but the keys sheet does not list it\n";
            check(false);
        }
        for (const auto& row : rows) {
            if (row.scoped) continue;
            check(!row.sequences.isEmpty());
            for (const auto& sequence : row.sequences) {
                if (live.answered.contains(sequence)) continue;
                std::cerr << "the keys sheet lists " << sequence.toStdString() << " (" << row.keys.toStdString()
                          << ") but no window Shortcut answers it\n";
                check(false);
            }
        }
        // The guide's table reads as the sheet does, keys and actions alike.
        const std::set<KeysLine> guide = guide_keyboard_table(qEnvironmentVariable("BLOKKILY_USAGE_DOC"));
        check(!guide.empty());
        const auto describe = [](const KeysLine& line) { return (line.first + " | " + line.second).toStdString(); };
        for (const auto& line : shown) {
            if (guide.contains(line)) continue;
            std::cerr << "docs/usage.md's key table leaves out " << describe(line) << '\n';
            check(false);
        }
        for (const auto& line : guide) {
            if (shown.contains(line)) continue;
            std::cerr << "docs/usage.md's key table has " << describe(line) << ", which the sheet does not\n";
            check(false);
        }
        ctx.reached("window layout: every window key is in the sheet, every sheet key is answered, and the guide lists the same keys and actions");
    }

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
