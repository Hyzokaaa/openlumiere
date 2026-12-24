// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// View-models that are not about playback: input, OSD, shell, actions.

#include "action_registry.h"
#include "actions_vm.h"
#include "input_controller.h"
#include "keymap.h"
#include "osd.h"
#include "osd_vm.h"
#include "shell_vm.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QKeySequence>
#include <QSignalSpy>
#include <QTest>
#include <QWheelEvent>

using namespace ol;

class TestUiVm : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void keyEventsBecomeChords()
    {
        QKeyEvent shiftRight(QEvent::KeyPress, Qt::Key_Right, Qt::ShiftModifier | Qt::KeypadModifier);
        const auto chord = InputController::chordFor(&shiftRight);
        QVERIFY(chord);
        // Keypad flag dropped (macOS sets it on arrows).
        QCOMPARE(*chord, InputChord::keyPress(Qt::Key_Right, Qt::ShiftModifier));

        QKeyEvent release(QEvent::KeyRelease, Qt::Key_Right, Qt::NoModifier);
        QVERIFY(!InputController::chordFor(&release));
    }

    void symbolsDoNotDependOnTheLayout()
    {
        // "+" is Shift+= on a US keyboard and a key of its own on a Spanish
        // one; "[" needs AltGr there.
        QKeyEvent plus(QEvent::KeyPress, Qt::Key_Plus, Qt::ShiftModifier);
        QCOMPARE(*InputController::chordFor(&plus), InputChord::keyPress(Qt::Key_Plus));
        QKeyEvent ctrlPlus(QEvent::KeyPress, Qt::Key_Plus, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(*InputController::chordFor(&ctrlPlus), InputChord::keyPress(Qt::Key_Plus, Qt::ControlModifier));
        QKeyEvent bracket(QEvent::KeyPress, Qt::Key_BracketLeft, Qt::GroupSwitchModifier);
        QCOMPARE(*InputController::chordFor(&bracket), InputChord::keyPress(Qt::Key_BracketLeft));
        QKeyEvent ntilde(QEvent::KeyPress, Qt::Key_Ntilde, Qt::ShiftModifier);
        QCOMPARE(*InputController::chordFor(&ntilde), InputChord::keyPress(Qt::Key_Ntilde));
        // Letters, digits and named keys keep Shift.
        QKeyEvent shiftZ(QEvent::KeyPress, Qt::Key_Z, Qt::ShiftModifier);
        QCOMPARE(*InputController::chordFor(&shiftZ), InputChord::keyPress(Qt::Key_Z, Qt::ShiftModifier));
        QKeyEvent shiftTab(QEvent::KeyPress, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(InputController::chordFor(&shiftTab)->modifiers, Qt::ShiftModifier);
    }

    void captureReportsInsteadOfActing()
    {
        ActionRegistry registry;
        int toggled = 0;
        QVERIFY(registry.add({QStringLiteral("playback.togglePause"), {}, [&](const QVariant &) { ++toggled; }, {}}));
        const Keymap keymap = Keymap::defaults();
        InputController input(&keymap, &registry);
        QObject target;
        QList<InputChord> got;
        int cancelled = 0;
        connect(&input, &InputController::captured, this, [&](const InputChord &c) { got << c; });
        connect(&input, &InputController::captureCancelled, this, [&] { ++cancelled; });

        input.startCapture();
        QKeyEvent ctrl(QEvent::KeyPress, Qt::Key_Control, Qt::ControlModifier);
        QVERIFY(input.eventFilter(&target, &ctrl)); // waits for the rest
        QVERIFY(got.isEmpty());
        QKeyEvent ctrlSpace(QEvent::KeyPress, Qt::Key_Space, Qt::ControlModifier);
        QVERIFY(input.eventFilter(&target, &ctrlSpace));
        QCOMPARE(got, (QList<InputChord>{InputChord::keyPress(Qt::Key_Space, Qt::ControlModifier)}));
        QVERIFY(!input.capturing());

        // Over again: the wheel, then Escape cancels.
        input.startCapture();
        QWheelEvent notch(QPointF(), QPointF(), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::AltModifier,
                          Qt::NoScrollPhase, false);
        QVERIFY(input.eventFilter(&target, &notch));
        QCOMPARE(got.last(), InputChord::of(InputChord::Kind::WheelDown, Qt::AltModifier));
        input.startCapture();
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QVERIFY(input.eventFilter(&target, &escape));
        QCOMPARE(cancelled, 1);
        QCOMPARE(got.size(), 2);

        // Back to normal: Space plays.
        QKeyEvent space(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
        QVERIFY(input.eventFilter(&target, &space));
        QCOMPARE(toggled, 1);
    }

    void touchScreenClicksAreLeftToTouchGestures()
    {
        ActionRegistry registry;
        int activated = 0;
        QVERIFY(registry.add({QStringLiteral("playback.activate"), {}, [&](const QVariant &) { ++activated; }, {}}));
        const Keymap keymap = Keymap::defaults();
        InputController input(&keymap, &registry);
        QObject target;

        QPointingDevice finger(QStringLiteral("touch"), 7, QInputDevice::DeviceType::TouchScreen,
                               QPointingDevice::PointerType::Finger, QInputDevice::Capability::Position, 10, 0);
        QMouseEvent fromTouch(QEvent::MouseButtonDblClick, QPointF(10, 10), QPointF(10, 10), Qt::LeftButton,
                              Qt::LeftButton, Qt::NoModifier, &finger);
        QVERIFY(!input.eventFilter(&target, &fromTouch));
        QCOMPARE(activated, 0);

        QMouseEvent fromMouse(QEvent::MouseButtonDblClick, QPointF(10, 10), QPointF(10, 10), Qt::LeftButton,
                              Qt::LeftButton, Qt::NoModifier);
        QVERIFY(input.eventFilter(&target, &fromMouse));
        QCOMPARE(activated, 1);
    }

    void doubleClickNeedsBothClicksOnTheVideo()
    {
        // Double clicking a menu item: the first click picks it (and the menu
        // closes), the second lands on the video. Not the video's.
        ActionRegistry registry;
        int activated = 0;
        QVERIFY(registry.add({QStringLiteral("playback.activate"), {}, [&](const QVariant &) { ++activated; }, {}}));
        const Keymap keymap = Keymap::defaults();
        InputController input(&keymap, &registry);
        QObject target;
        bool menuOpen = true;
        input.setClickArea([&](QPointF, QEvent::Type) { return !menuOpen; });

        const auto event = [](QEvent::Type type) {
            return QMouseEvent(type, QPointF(10, 10), QPointF(10, 10), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        };
        QMouseEvent first = event(QEvent::MouseButtonPress);
        QVERIFY(!input.eventFilter(&target, &first)); // on the menu
        menuOpen = false;
        QMouseEvent second = event(QEvent::MouseButtonPress);
        QMouseEvent dbl = event(QEvent::MouseButtonDblClick);
        input.eventFilter(&target, &second);
        QVERIFY(!input.eventFilter(&target, &dbl));
        QCOMPARE(activated, 0);

        // Later, a real double click on the video.
        QTest::qWait(InputController::doubleClickIntervalMs() + 50);
        QMouseEvent again = event(QEvent::MouseButtonPress);
        QMouseEvent dblAgain = event(QEvent::MouseButtonDblClick);
        input.eventFilter(&target, &again);
        QVERIFY(input.eventFilter(&target, &dblAgain));
        QCOMPARE(activated, 1);
    }

    void filterTriggersBoundActionsOnly()
    {
        ActionRegistry registry;
        QVariant got;
        QVERIFY(registry.add({QStringLiteral("playback.seek"), {}, [&](const QVariant &a) { got = a; }, {}}));
        const Keymap keymap = Keymap::defaults();
        InputController input(&keymap, &registry);
        QObject target;

        QKeyEvent left(QEvent::KeyPress, Qt::Key_Left, Qt::NoModifier);
        QVERIFY(input.eventFilter(&target, &left));
        QCOMPARE(got.toDouble(), -5.0);

        QKeyEvent unbound(QEvent::KeyPress, Qt::Key_F12, Qt::NoModifier);
        QVERIFY(!input.eventFilter(&target, &unbound));
    }

    void wheelNeedsAFullNotch()
    {
        ActionRegistry registry;
        int steps = 0;
        QVERIFY(registry.add({QStringLiteral("audio.volumeStep"), {}, [&](const QVariant &) { ++steps; }, {}}));
        const Keymap keymap = Keymap::defaults();
        InputController input(&keymap, &registry);
        QObject target;

        const auto wheel = [](int dy) {
            return QWheelEvent(QPointF(), QPointF(), QPoint(), QPoint(0, dy), Qt::NoButton, Qt::NoModifier,
                               Qt::NoScrollPhase, false);
        };
        auto half = wheel(60);
        input.eventFilter(&target, &half);
        QCOMPARE(steps, 0); // touchpad-sized delta
        input.eventFilter(&target, &half);
        QCOMPARE(steps, 1);
    }

    void osdShowsThenHides()
    {
        Osd osd;
        OsdVm vm(&osd, 50);
        osd.show(QStringLiteral("Volume 80%"));
        QVERIFY(vm.visible());
        QCOMPARE(vm.text(), QStringLiteral("Volume 80%"));
        QTRY_VERIFY(!vm.visible());
    }

    void shellActions()
    {
        ActionRegistry registry;
        ShellVm shell;
        QVERIFY(shell.registerInto(registry));

        QVERIFY(!registry.trigger(QStringLiteral("view.exitFullscreen"))); // disabled when windowed
        QVERIFY(registry.trigger(QStringLiteral("view.toggleFullscreen")));
        QVERIFY(shell.fullscreen());
        QVERIFY(registry.trigger(QStringLiteral("view.exitFullscreen")));
        QVERIFY(!shell.fullscreen());

        QVERIFY(registry.trigger(QStringLiteral("view.toggleStats")));
        QVERIFY(shell.statsVisible());

        // Escape: fullscreen → window → minimized.
        QSignalSpy minimize(&shell, &ShellVm::minimizeRequested);
        QVERIFY(registry.trigger(QStringLiteral("view.toggleFullscreen")));
        QVERIFY(registry.trigger(QStringLiteral("view.escape")));
        QVERIFY(!shell.fullscreen());
        QCOMPARE(minimize.count(), 0);
        int pauses = 0;
        QVERIFY(registry.add({QStringLiteral("playback.pause"), QStringLiteral("Pause"),
                              [&](const QVariant &) { ++pauses; }, {}}));
        QVERIFY(registry.trigger(QStringLiteral("view.escape")));
        QCOMPARE(minimize.count(), 1);
        // Minimizing with Escape pauses.
        QCOMPARE(pauses, 1);

        // An open prompt closes first, and nothing else happens.
        bool promptOpen = true;
        QVERIFY(registry.add({QStringLiteral("updates.dismiss"), QStringLiteral("Not now"),
                              [&](const QVariant &) { promptOpen = false; }, [&] { return promptOpen; }}));
        QVERIFY(registry.trigger(QStringLiteral("view.toggleFullscreen")));
        QVERIFY(registry.trigger(QStringLiteral("view.escape")));
        QVERIFY(!promptOpen);
        QVERIFY(shell.fullscreen());
        QVERIFY(registry.trigger(QStringLiteral("view.escape")));
        QVERIFY(!shell.fullscreen());
    }

    void actionsVmReportsState()
    {
        ActionRegistry registry;
        ShellVm shell;
        QVERIFY(shell.registerInto(registry));
        const Keymap keymap = Keymap::defaults();
        ActionsVm vm(&registry, &keymap);

        QVERIFY(!vm.isEnabled(QStringLiteral("view.exitFullscreen")));
        QVERIFY(vm.trigger(QStringLiteral("view.toggleFullscreen")));
        QVERIFY(vm.isEnabled(QStringLiteral("view.exitFullscreen")));
        QVERIFY(!vm.trigger(QStringLiteral("unknown")));
        QCOMPARE(vm.title(QStringLiteral("view.toggleStats")), QStringLiteral("Statistics"));
        // Native text: "Shift+Right" on Linux and Windows, "⇧→" on macOS.
        const auto native = [](QKeyCombination k) { return QKeySequence(k).toString(QKeySequence::NativeText); };
        QCOMPARE(vm.shortcut(QStringLiteral("view.toggleStats")), native(Qt::Key_I));
        QCOMPARE(vm.shortcut(QStringLiteral("playback.seek"), 60.0), native(Qt::ShiftModifier | Qt::Key_Right));
        QVERIFY(vm.shortcut(QStringLiteral("playback.seek"), 60.0) != vm.shortcut(QStringLiteral("playback.seek"), 5.0));
        QVERIFY(vm.shortcut(QStringLiteral("view.closePanel")).isEmpty());
    }

    void panelToggles()
    {
        ActionRegistry registry;
        ShellVm shell;
        QVERIFY(shell.registerInto(registry));
        QSignalSpy changed(&shell, &ShellVm::panelChanged);

        QVERIFY(!registry.trigger(QStringLiteral("view.closePanel"))); // nothing open
        QVERIFY(registry.trigger(QStringLiteral("view.togglePlaylist")));
        QCOMPARE(shell.panel(), ShellVm::Panel::Playlist);
        QVERIFY(registry.trigger(QStringLiteral("view.toggleSubtitlePanel")));
        QCOMPARE(shell.panel(), ShellVm::Panel::Subtitles);
        QVERIFY(registry.trigger(QStringLiteral("view.toggleSubtitlePanel")));
        QCOMPARE(shell.panel(), ShellVm::Panel::None);
        QCOMPARE(changed.count(), 3);
    }

    void dialogsAreRequested()
    {
        ActionRegistry registry;
        ShellVm shell;
        QVERIFY(shell.registerInto(registry));
        QSignalSpy open(&shell, &ShellVm::openFileRequested);
        QSignalSpy subs(&shell, &ShellVm::loadSubtitleRequested);
        QVERIFY(registry.trigger(QStringLiteral("file.openDialog")));
        QVERIFY(registry.trigger(QStringLiteral("subtitles.loadDialog")));
        QCOMPARE(open.count(), 1);
        QCOMPARE(subs.count(), 1);
    }
};

QTEST_GUILESS_MAIN(TestUiVm)
#include "tst_ui_vm.moc"
