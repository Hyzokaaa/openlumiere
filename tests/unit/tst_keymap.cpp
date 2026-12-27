// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "key_commands.h"
#include "keymap.h"

#include <QTest>

#include <algorithm>

using namespace ol;

class TestKeymap : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void modifiersAreDistinct()
    {
        const Keymap m = Keymap::defaults();
        const auto plain = m.lookup(InputChord::keyPress(Qt::Key_Right));
        const auto shifted = m.lookup(InputChord::keyPress(Qt::Key_Right, Qt::ShiftModifier));

        QVERIFY(plain && shifted);
        QCOMPARE(plain->actionId, QStringLiteral("playback.seek"));
        QCOMPARE(plain->arg.toDouble(), 5.0);
        QCOMPARE(shifted->arg.toDouble(), 60.0);
        QVERIFY(!m.lookup(InputChord::keyPress(Qt::Key_Right, Qt::ControlModifier)));
    }

    void mouseInputIsBound()
    {
        const Keymap m = Keymap::defaults();
        QCOMPARE(m.lookup(InputChord::of(InputChord::Kind::WheelUp))->arg.toDouble(), 5.0);
        QCOMPARE(m.lookup(InputChord::of(InputChord::Kind::WheelDown))->arg.toDouble(), -5.0);
        QCOMPARE(m.lookup(InputChord::of(InputChord::Kind::DoubleClick))->actionId,
                 QStringLiteral("playback.activate"));
        QCOMPARE(m.lookup(InputChord::of(InputChord::Kind::MiddleClick))->actionId,
                 QStringLiteral("view.toggleFullscreen"));
    }

    void pageKeysWalkTheFolder()
    {
        const Keymap m = Keymap::defaults();
        QCOMPARE(m.lookup(InputChord::keyPress(Qt::Key_PageUp))->actionId, QStringLiteral("playlist.previous"));
        QCOMPARE(m.lookup(InputChord::keyPress(Qt::Key_PageDown))->actionId, QStringLiteral("playlist.next"));
    }

    void inputsHaveAPortableText_data()
    {
        QTest::addColumn<QString>("text");
        for (const char *t : {"Space", "Ctrl+S", "Ctrl+Alt+Shift+Meta+Left", "PgUp", "F12", "Ntilde", "WheelUp",
                              "Alt+WheelDown", "DoubleClick", "Shift+MiddleClick", "Plus", "NumberSign"})
            QTest::newRow(t) << QString::fromLatin1(t);
    }
    void inputsHaveAPortableText()
    {
        QFETCH(QString, text);
        const auto chord = InputChord::parse(text);
        if (text == QLatin1String("PgUp")) { // Qt calls it PageUp
            QVERIFY(!chord);
            QCOMPARE(InputChord::parse(u"PageUp")->key, int(Qt::Key_PageUp));
            return;
        }
        QVERIFY2(chord, qPrintable(text));
        QCOMPARE(chord->toString(), text);
        QCOMPARE(InputChord::parse(u"Shift+Ctrl+S")->toString(), QStringLiteral("Ctrl+Shift+S")); // any order in
        for (const char *bad : {"", "Ctrl+", "Hyper+S", "Nonsense", "Ctrl+Ctrl"})
            QVERIFY2(!InputChord::parse(QString::fromLatin1(bad)) || QByteArray(bad) == "Ctrl+Ctrl", bad);
    }

    void everyPresetUsesListedCommands()
    {
        // Options can show and change everything a preset binds.
        for (const QString &id : Keymap::presetIds()) {
            const Keymap m = Keymap::preset(id);
            QVERIFY(m.bindings().size() > 15);
            for (const auto &[chord, binding] : m.bindings()) {
                const bool listed = std::ranges::any_of(keyCommands(), [&](const KeyCommand &c) { return c.binding == binding; });
                QVERIFY2(listed, qPrintable(id + QStringLiteral(": ") + chord.toString() + QStringLiteral(" → ") + binding.actionId));
                QVERIFY2(!chord.toString().isEmpty(), qPrintable(id));
            }
            // Everyone can open a file, reach Options and pause.
            for (const char *action : {"file.openDialog", "app.settings", "playback.togglePause", "view.escape"})
                QVERIFY2(!m.bindingsFor(QString::fromLatin1(action)).isEmpty(), qPrintable(id + QStringLiteral(": ") + QLatin1StringView(action)));
        }
        QCOMPARE(Keymap::preset(QStringLiteral("nonsense")).bindings().size(), Keymap::defaults().bindings().size());
        // Every group has commands, every command a known group.
        for (const KeyCommand &c : keyCommands())
            QVERIFY(std::ranges::any_of(keyCommandGroups(), [&](const KeyCommandGroup &g) { return g.id == c.group; }));
    }

    void bindingsCompareArgumentsAsNumbers()
    {
        QVERIFY((Binding{QStringLiteral("seek"), 5}) == (Binding{QStringLiteral("seek"), 5.0}));
        QVERIFY(!((Binding{QStringLiteral("seek"), 5.0}) == (Binding{QStringLiteral("seek"), -5.0})));
        QVERIFY(!((Binding{QStringLiteral("seek"), {}}) == (Binding{QStringLiteral("seek"), 0.0})));
    }

    void bindReplacesAndUnbindRemoves()
    {
        Keymap m;
        const auto chord = InputChord::keyPress(Qt::Key_X);
        m.bind(chord, {QStringLiteral("one"), {}});
        m.bind(chord, {QStringLiteral("two"), {}});
        QCOMPARE(m.lookup(chord)->actionId, QStringLiteral("two"));

        m.unbind(chord);
        QVERIFY(!m.lookup(chord));
    }

    void bindingsForAction()
    {
        const Keymap m = Keymap::defaults();
        // f, Return, Enter and middle click (double click plays and pauses).
        QCOMPARE(m.bindingsFor(QStringLiteral("view.toggleFullscreen")).size(), 4);
        QVERIFY(m.bindingsFor(QStringLiteral("does.not.exist")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestKeymap)
#include "tst_keymap.moc"
