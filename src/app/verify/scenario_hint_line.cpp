// features/hint_line.feature, run by the bdd_hint_line gate ("--scenario
// hint_line"). The pointer is moved over the rendered window as a producer
// moves it, Shift and Ctrl are held and let go at the window, and a fader is
// dragged; what the strip at the foot of the window says back is read from
// its own labels.

#include "verify/harness.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QQuickItem>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <optional>
#include <source_location>
#include <vector>

namespace blokkily::verify {
namespace {

// The strip's height while it is shown, which the editors get back when it
// is turned off.
constexpr double kHintLineHeight = 22.0;

// Whether some visible text under root reads wanted.
bool shows_text(QQuickItem* root, const QString& wanted) {
    if (root == nullptr || !root->isVisible() || root->opacity() <= 0.0) return false;
    if (root->inherits("QQuickText") && root->property("text").toString() == wanted) return true;
    for (auto* child : root->childItems())
        if (shows_text(child, wanted)) return true;
    return false;
}

// How many visible texts under root still squeeze gesture help into one
// line, the way the editors' headers used to ("drag draws  |  ..." or
// "TYPE ZSXDCVGBHNJM  ·  TAB CHANNEL").
bool hint_separated(const QString& text) {
    return text.contains(QStringLiteral("  |  ")) || text.contains(QStringLiteral("  ·  "));
}
int squeezed_hints(QQuickItem* root) {
    if (root == nullptr || !root->isVisible()) return 0;
    int found = 0;
    if (root->inherits("QQuickText") && hint_separated(root->property("text").toString())) {
        std::cerr << "hint line: a header still reads \""
                  << root->property("text").toString().toStdString() << "\"\n";
        ++found;
    }
    for (auto* child : root->childItems()) found += squeezed_hints(child);
    return found;
}

void run_hint_line(VerifyContext& ctx) {
    auto* const window = ctx.window;
    auto& song = ctx.song;
    auto& controller = ctx.controller;
    const auto check = [&ctx](bool ok, std::source_location at = std::source_location::current()) {
        if (!ok) std::cerr << "hint line: check failed at line " << at.line() << '\n';
        ctx.check(ok);
    };
    const auto layout = [window] {
        for (int pass = 0; pass < 3; ++pass) {
            QCoreApplication::processEvents();
            (void)window->grabWindow();
        }
    };
    const auto centre = [](QQuickItem* item) { return QPointF(item->width() / 2, item->height() / 2); };
    // The pointer comes to rest over the item, no button held.
    const auto hover = [&](QQuickItem* item, std::optional<QPointF> at = std::nullopt) {
        if (item == nullptr) return;
        ctx.mouse_at(item, at.value_or(centre(item)), QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
        layout();
    };
    const auto click = [&](const char* name) {
        auto* item = ctx.named(QString::fromLatin1(name));
        check(item != nullptr && item->isVisible());
        if (item != nullptr) ctx.click_at(item, centre(item), Qt::LeftButton);
        layout();
    };
    // A modifier key pressed or let go at the window, as the keyboard sends it.
    const auto modifier = [&](Qt::Key key, Qt::KeyboardModifier flag, bool down) {
        QKeyEvent event(down ? QEvent::KeyPress : QEvent::KeyRelease, key,
                        down ? Qt::KeyboardModifiers(flag) : Qt::KeyboardModifiers(Qt::NoModifier));
        QCoreApplication::sendEvent(window, &event);
        layout();
    };

    auto* line = ctx.named(QStringLiteral("hintLine"));
    const auto reading = [&] { return line != nullptr ? line->property("reading").toString() : QString(); };
    const auto cut_short = [&] { return line == nullptr || line->property("cutShort").toBool(); };
    // The gestures the line lists now, each one item.
    const auto gestures = [&] {
        std::vector<QQuickItem*> found;
        for (int index = 0; line != nullptr; ++index) {
            auto* gesture = VerifyContext::child_named(line, QStringLiteral("hintGesture%1").arg(index));
            if (gesture == nullptr || !gesture->isVisible()) break;
            found.push_back(gesture);
        }
        return found;
    };
    const auto says = [](QQuickItem* gesture) { return gesture->property("reading").toString(); };
    const auto lists = [&](const QString& wanted) {
        for (auto* gesture : gestures())
            if (says(gesture).contains(wanted)) return true;
        std::cerr << "hint line: \"" << wanted.toStdString() << "\" is not in \""
                  << reading().toStdString() << "\"\n";
        return false;
    };

    check(controller.verifyClap(ctx.parser.value("clap-fixture")));
    check(window->setProperty("view", "ALL"));
    song.selectTrack(0);
    layout();

    check(line != nullptr);
    if (line == nullptr) {
        ctx.finish("the window has no hint line");
        return;
    }
    // At rest it points at the list of keys.
    check(VerifyContext::usable(line, 900, kHintLineHeight));
    check(reading().contains("Ctrl+/"));

    // ------------------------------------------------ a button and its key
    auto* save = ctx.named(QStringLiteral("saveProjectButton"));
    check(VerifyContext::usable(save, 20, 16));
    hover(save);
    std::cerr << "hint line: over SAVE it reads \"" << reading().toStdString() << "\"\n";
    check(reading().contains("Ctrl+S"));
    check(VerifyContext::reads_whole(ctx.named(QStringLiteral("hintSentence")), reading()));
    check(!cut_short() && VerifyContext::usable(line, 900, kHintLineHeight));
    // The line says it, so no tooltip covers the panel too.
    check(save != nullptr && !save->property("tipShowing").toBool());
    // The transport's buttons are drawn by hand rather than as chips, and
    // say what they do on the line all the same.
    auto* play = ctx.named(QStringLiteral("playButton"));
    check(VerifyContext::usable(play, 20, 16));
    hover(play);
    check(reading() == QStringLiteral("Play / pause (Space)"));
    ctx.reached("hint line: resting on a button says what it does and its key");

    // ------------------------------------------- each editor's own gestures
    // An empty bar of the first track, in view.
    QQuickItem* empty_bar = nullptr;
    for (int bar = 0; bar < song.bars() && empty_bar == nullptr; ++bar) {
        auto* cell = ctx.named(QStringLiteral("clip0-%1").arg(bar));
        if (cell != nullptr && !cell->property("filled").toBool() && cell->isVisible()) empty_bar = cell;
    }
    check(empty_bar != nullptr);
    hover(empty_bar);
    std::cerr << "hint line: over an empty bar it reads \"" << reading().toStdString() << "\"\n";
    check(reading().startsWith("ARRANGEMENT"));
    check(lists("CLICK places") && lists("CTRL+CLICK") && lists("SHIFT+CLICK") && lists("RIGHT-CLICK"));
    check(!cut_short());

    hover(ctx.named(QStringLiteral("rollInput")));
    std::cerr << "hint line: over the roll it reads \"" << reading().toStdString() << "\"\n";
    check(reading().startsWith("PIANO ROLL"));
    check(lists("draws") && lists("moves") && lists("lengthens") && lists("RIGHT-CLICK erases") &&
          lists("SHIFT+CLICK chooses"));
    check(!cut_short());

    // The tracker's keys and gestures, which its header used to squeeze
    // into one line cut off at the window's width.
    hover(ctx.named(QStringLiteral("trackerScroll")), QPointF(120, 60));
    std::cerr << "hint line: over the tracker it reads \"" << reading().toStdString() << "\"\n";
    check(reading().startsWith("TRACKER") && lists("types notes") && lists("TAB next channel") &&
          lists("CTRL+←/→"));
    check(!cut_short());
    hover(ctx.named(QStringLiteral("rollArea")), QPointF(8, 40));
    check(reading().startsWith("KEYS") && lists("CTRL+WHEEL zooms steps") && lists("SHIFT+WHEEL"));

    hover(ctx.named(QStringLiteral("rulerBar0")));
    check(reading().startsWith("RULER") && lists("SHIFT+CLICK sets IN") && lists("CTRL+CLICK sets OUT"));
    hover(ctx.named(QStringLiteral("stepPaint")), QPointF(10, 10));
    check(reading().startsWith("STEP GRID") && lists("paints") && lists("RIGHT-CLICK erases"));
    auto* fader = ctx.named(QStringLiteral("gainDial0Slider"));
    check(VerifyContext::usable(fader, 100, 16));
    hover(fader);
    std::cerr << "hint line: over the fader it reads \"" << reading().toStdString() << "\"\n";
    check(reading().startsWith("GAIN") && lists("SHIFT+DRAG") && lists("DOUBLE-CLICK resets"));
    hover(ctx.named(QStringLiteral("gainDial0Readout")));
    check(reading().startsWith("GAIN") && lists("DOUBLE-CLICK types a value"));
    ctx.reached("hint line: each editor lists its gestures where the pointer is");

    // ----------------------------------------- a held modifier lights its own
    hover(empty_bar);
    const auto lit = [](QQuickItem* gesture) { return gesture->property("lit").toBool(); };
    const auto dimmed = [](QQuickItem* gesture) { return gesture->opacity() < 0.5; };
    modifier(Qt::Key_Shift, Qt::ShiftModifier, true);
    {
        int lit_count = 0;
        for (auto* gesture : gestures()) {
            const bool shifted = says(gesture).startsWith("SHIFT+");
            check(lit(gesture) == shifted && dimmed(gesture) == !shifted);
            lit_count += lit(gesture) ? 1 : 0;
        }
        check(lit_count == 1);
        // The evidence: the arrangement's gestures with Shift held.
        check(ctx.save_screenshot());
    }
    modifier(Qt::Key_Shift, Qt::ShiftModifier, false);
    for (auto* gesture : gestures()) check(!lit(gesture) && gesture->opacity() == 1.0);

    // Ctrl held when the window loses the keyboard (another window took it)
    // never comes back up stuck.
    modifier(Qt::Key_Control, Qt::ControlModifier, true);
    {
        int lit_count = 0;
        for (auto* gesture : gestures()) lit_count += lit(gesture) ? 1 : 0;
        check(lit_count >= 1);
        QFocusEvent away(QEvent::FocusOut, Qt::ActiveWindowFocusReason);
        QCoreApplication::sendEvent(window, &away);
        layout();
        for (auto* gesture : gestures()) check(!lit(gesture) && !dimmed(gesture));
        QFocusEvent back(QEvent::FocusIn, Qt::ActiveWindowFocusReason);
        QCoreApplication::sendEvent(window, &back);
        layout();
    }
    // Shift held when the producer switches to another application is let
    // go too, though the window itself was never told it lost the keys.
    modifier(Qt::Key_Shift, Qt::ShiftModifier, true);
    {
        int lit_count = 0;
        for (auto* gesture : gestures()) lit_count += lit(gesture) ? 1 : 0;
        check(lit_count == 1);
        QApplicationStateChangeEvent inactive(Qt::ApplicationInactive);
        QCoreApplication::sendEvent(QCoreApplication::instance(), &inactive);
        layout();
        for (auto* gesture : gestures()) check(!lit(gesture) && !dimmed(gesture));
        QApplicationStateChangeEvent active(Qt::ApplicationActive);
        QCoreApplication::sendEvent(QCoreApplication::instance(), &active);
        layout();
    }
    ctx.reached("hint line: holding a modifier lights the gesture it unlocks");

    // ---------------------------------------- a fader's value while dragged
    auto* gain_readout = ctx.named(QStringLiteral("gainDial0Readout"));
    auto* value = ctx.named(QStringLiteral("hintValue"));
    check(gain_readout != nullptr && value != nullptr);
    if (fader != nullptr && gain_readout != nullptr && value != nullptr) {
        auto* handle = fader->property("handle").value<QQuickItem*>();
        const QPointF from = handle != nullptr
            ? handle->mapToItem(fader, QPointF(handle->width() / 2, handle->height() / 2))
            : centre(fader);
        // The pointer comes to the handle before it takes hold, as a hand does.
        hover(fader, from);
        ctx.mouse_at(fader, from, QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
        layout();
        int matched = 0;
        for (int step = 1; step <= 8; ++step) {
            ctx.mouse_at(fader, from - QPointF(6.0 * step, 0), QEvent::MouseMove, Qt::NoButton,
                         Qt::LeftButton);
            layout();
            const auto strip = gain_readout->property("text").toString();
            const auto shown = value->property("text").toString();
            if (!strip.isEmpty() && shown == strip && value->isVisible()) ++matched;
            else std::cerr << "hint line: the strip reads \"" << strip.toStdString()
                           << "\" and the line \"" << shown.toStdString() << "\"\n";
        }
        std::cerr << "hint line: dragged to " << song.song().tracks.at(0).mix.gain_db
                  << " dB, the line matched the strip at " << matched << " of 8 steps\n";
        check(matched == 8 && song.song().tracks.at(0).mix.gain_db < -1.0);
        ctx.mouse_at(fader, from - QPointF(48, 0), QEvent::MouseButtonRelease, Qt::LeftButton,
                     Qt::NoButton);
        layout();
        // Let go with the pointer still resting on the fader: the line goes
        // back to the fader's gestures, and the value goes with the hold.
        const bool still_over = reading().startsWith("GAIN");
        const bool value_gone = value->property("text").toString().isEmpty() || !value->isVisible();
        if (!value_gone) std::cerr << "hint line: let go, the line still reads the value \""
                                   << value->property("text").toString().toStdString() << "\"\n";
        check(still_over && value_gone);
        check(song.undo());
        layout();
    }
    ctx.reached("hint line: dragging a fader shows its value as it moves");

    // ----------------------------------------- no hint squeezed into a header
    check(ctx.named(QStringLiteral("arrangementHint")) == nullptr);
    check(ctx.named(QStringLiteral("stepGridHint")) == nullptr);
    check(squeezed_hints(ctx.named(QStringLiteral("editorArea"))) == 0);
    auto* title = ctx.named(QStringLiteral("patternTitle"));
    check(title != nullptr && VerifyContext::reads_whole(title, title->property("text").toString()));
    for (const char* chip : {"viewSETTINGS", "keysButton", "helpButton", "guideButton", "followButton",
                             "arrangeZoomIn", "rollSpanIn", "rollUp"})
        check(VerifyContext::usable(ctx.named(QString::fromLatin1(chip)), 18, 16));
    ctx.reached("hint line: the editors' headers carry no elided hints");

    // An editor put away under a still pointer stops speaking for itself.
    hover(ctx.named(QStringLiteral("rollInput")));
    check(reading().startsWith("PIANO ROLL"));
    check(window->setProperty("view", "STEP"));
    layout();
    std::cerr << "hint line: the roll put away, it reads \"" << reading().toStdString() << "\"\n";
    check(!reading().startsWith("PIANO ROLL"));
    auto* roll = ctx.named(QStringLiteral("rollInput"));
    check(roll == nullptr || !roll->isVisible());
    check(window->setProperty("view", "ALL"));
    layout();

    // ------------------------------------- off, and the tooltips come back
    auto* editors = ctx.named(QStringLiteral("editorScroll"));
    const double editors_before = editors != nullptr ? editors->height() : 0.0;
    click("viewSETTINGS");
    auto* toggle = ctx.named(QStringLiteral("hintLineSetting"));
    check(toggle != nullptr && toggle->property("on").toBool());
    // Scrolled into view, as a producer scrolls down the settings to it.
    if (toggle != nullptr && editors != nullptr) {
        const double top = toggle->mapToItem(editors, QPointF(0, 0)).y();
        if (top < 0 || top + toggle->height() > editors->height())
            editors->setProperty("contentY", std::max(0.0, editors->property("contentY").toDouble() + top -
                                                               editors->height() / 2.0));
        layout();
    }
    click("hintLineSetting");
    check(controller.uiSettings().value("ui/hintLine").toBool() == false);
    check(toggle != nullptr && !toggle->property("on").toBool());
    // Scrolled back up, where the gear is, to close SETTINGS.
    if (editors != nullptr) editors->setProperty("contentY", 0.0);
    layout();
    click("viewSETTINGS");
    check(window->property("view").toString() == QStringLiteral("ALL"));
    const bool gone = !line->isVisible() || line->height() == 0.0;
    const double editors_after = editors != nullptr ? editors->height() : 0.0;
    std::cerr << "hint line: off, the editors went from " << editors_before << " to " << editors_after
              << " px\n";
    check(gone && std::abs(editors_after - editors_before - kHintLineHeight) < 0.5);
    hover(empty_bar);
    hover(save);
    check(save != nullptr && save->property("tipShowing").toBool());
    // Qt's tooltip waits out its delay before it shows.
    const auto tooltip_shows = [&](const QString& tip) {
        QElapsedTimer clock;
        clock.start();
        while (!shows_text(window->contentItem(), tip) && clock.elapsed() < 3000) VerifyContext::settle(50);
        return shows_text(window->contentItem(), tip);
    };
    check(tooltip_shows(QStringLiteral("Save (Ctrl+S)")));
    hover(play);
    check(tooltip_shows(QStringLiteral("Play / pause (Space)")));
    ctx.reached("hint line: the hint line can be turned off and tooltips come back");

    // ------------------------------------------------- the German line fits
    controller.setUiSetting(QStringLiteral("ui/hintLine"), true);
    controller.setUiSetting(QStringLiteral("ui/language"), QStringLiteral("de"));
    layout();
    line = ctx.named(QStringLiteral("hintLine"));
    hover(ctx.named(QStringLiteral("rollInput")));
    hover(ctx.named(QStringLiteral("trackerScroll")), QPointF(120, 60));
    std::cerr << "hint line: over the German tracker it reads \"" << reading().toStdString() << "\"\n";
    check(reading().startsWith("TRACKER") && !cut_short());
    hover(empty_bar);
    std::cerr << "hint line: in German it reads \"" << reading().toStdString() << "\"\n";
    check(line != nullptr && line->isVisible() && reading().contains("KLICK") && !cut_short());
    if (ctx.parser.isSet("screenshot")) {
        const QString path = ctx.parser.value("screenshot");
        check(ctx.save_screenshot_to(path.left(path.size() - 4) + QStringLiteral("-de.png")));
    }
    controller.setUiSetting(QStringLiteral("ui/language"), QStringLiteral("en"));
    ctx.reached("hint line: the arrangement's gestures fit in German too");

    ctx.finish("the hint line says what is under the pointer, lights what a held key unlocks, "
               "reads a dragged fader's value and gives way to tooltips when off");
}

[[maybe_unused]] const bool registered = register_scenario("hint_line", run_hint_line);

} // namespace
} // namespace blokkily::verify
