// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "action_registry.h"
#include "fake_player_backend.h"
#include "player_preferences.h"
#include "player_state.h"
#include "languages.h"
#include "osd.h"
#include "settings_file.h"
#include "settings_schema.h"
#include "settings_store.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace ol;

namespace {

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

} // namespace

class TestSettings : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void defaults()
    {
        SettingsStore store;
        QCOMPARE(store.doubleValue(settings::kVolume), 100.0);
        QCOMPARE(store.stringValue(settings::kHwdec), QStringLiteral("auto-safe"));
        QVERIFY(store.boolValue(settings::kResume));
    }

    void validationRejectsWithoutClamping()
    {
        SettingsStore store;
        QCOMPARE(store.set(settings::kVolume, 500.0).error().code, Error::Code::InvalidArgument);
        QCOMPARE(store.set(settings::kHwdec, QStringLiteral("cuda-magic")).error().code, Error::Code::InvalidArgument);
        QCOMPARE(store.set(settings::kResume, QStringLiteral("yes")).error().code, Error::Code::InvalidArgument);
        QCOMPARE(store.set(QStringLiteral("no.such.key"), 1).error().code, Error::Code::NotFound);
        QCOMPARE(store.doubleValue(settings::kVolume), 100.0);
        // Integers are fine for doubles.
        QVERIFY(store.set(settings::kVolume, 40));
        QCOMPARE(store.doubleValue(settings::kVolume), 40.0);
    }

    void colourSettingsTakeTheUsersOwn()
    {
        SettingsStore store;
        QCOMPARE(store.stringValue(settings::kAccent), QStringLiteral("#2dd4bf"));
        QCOMPARE(store.stringValue(settings::kTheme), QStringLiteral("dark"));
        QVERIFY(store.stringValue(settings::kTint).isEmpty());
        // Ours, the system's, or any #rrggbb (kept in lower case).
        QVERIFY(store.set(settings::kAccent, QStringLiteral("system")));
        QVERIFY(store.set(settings::kAccent, QStringLiteral("#A1B2C3")));
        QCOMPARE(store.stringValue(settings::kAccent), QStringLiteral("#a1b2c3"));
        QVERIFY(store.set(settings::kTint, QStringLiteral("#123456")));
        QVERIFY(store.set(settings::kTint, QString()));
        for (const QString bad : {QStringLiteral("blue"), QStringLiteral("#12345"), QStringLiteral("#1234567"),
                                  QStringLiteral("12345g")})
            QCOMPARE(store.set(settings::kAccent, bad).error().code, Error::Code::InvalidArgument);
        // See-through panels: 40 % to 100 %.
        QVERIFY(store.set(settings::kPanelOpacity, 70));
        QCOMPARE(store.set(settings::kPanelOpacity, 20).error().code, Error::Code::InvalidArgument);
        QVERIFY(store.boolValue(settings::kPanelBlur));
        // Only colour settings take any colour.
        QCOMPARE(store.set(settings::kTheme, QStringLiteral("#123456")).error().code, Error::Code::InvalidArgument);
        QCOMPARE(store.set(settings::kSubtitleBorder, QStringLiteral("#123456")).error().code, Error::Code::InvalidArgument);
        // And they survive a restart.
        QVERIFY(store.set(settings::kAccent, QStringLiteral("#a1b2c3")));
        SettingsStore again;
        QVERIFY(again.loadJson(store.toJson()));
        QCOMPARE(again.stringValue(settings::kAccent), QStringLiteral("#a1b2c3"));
    }

    void cycleStepsThroughTheChoices()
    {
        SettingsStore store;
        ActionRegistry registry;
        Osd osd;
        QSignalSpy shown(&osd, &Osd::message);
        QVERIFY(store.registerInto(registry, &osd));
        QCOMPARE(store.stringValue(settings::kStayOnTop), QStringLiteral("never"));
        QVERIFY(registry.trigger(QStringLiteral("settings.cycle"), settings::kStayOnTop));
        QCOMPARE(store.stringValue(settings::kStayOnTop), QStringLiteral("playing"));
        // Says what it is now.
        QCOMPARE(shown.count(), 1);
        QCOMPARE(shown.first().at(0).toString(), QStringLiteral("Stay on top: While playing"));
        QVERIFY(store.cycle(settings::kStayOnTop));
        QCOMPARE(store.stringValue(settings::kStayOnTop), QStringLiteral("always"));
        QVERIFY(store.cycle(settings::kStayOnTop)); // and back to the first
        QCOMPARE(store.stringValue(settings::kStayOnTop), QStringLiteral("never"));
        // Only settings with choices.
        QCOMPARE(store.cycle(settings::kVolume).error().code, Error::Code::InvalidArgument);
        QCOMPARE(store.cycle(QStringLiteral("no.such.key")).error().code, Error::Code::InvalidArgument);
    }

    void olderVersionsKeepWhatTheyDoNotKnow()
    {
        // A file written by a newer version: a setting this one lacks, and a
        // value it cannot read. Both survive this version saving.
        SettingsStore store;
        const auto warnings = store.loadJson(
            R"({"schemaVersion":2,"settings":{"future.setting":{"a":1},"audio.volume":40,"video.hwdec":"future-decoder"}})");
        QVERIFY(warnings);
        QCOMPARE(warnings->size(), 2);
        QCOMPARE(store.doubleValue(settings::kVolume), 40.0);
        QCOMPARE(store.stringValue(settings::kHwdec), QStringLiteral("auto-safe")); // its default, meanwhile
        QVERIFY(store.set(settings::kVolume, 55.0));
        const QJsonObject saved = QJsonDocument::fromJson(store.toJson()).object().value(QStringLiteral("settings")).toObject();
        QCOMPARE(saved.value(QStringLiteral("future.setting")).toObject().value(QStringLiteral("a")).toInt(), 1);
        QCOMPARE(saved.value(QStringLiteral("video.hwdec")).toString(), QStringLiteral("future-decoder"));
        QCOMPARE(saved.value(settings::kVolume).toDouble(), 55.0);
        // Once the user chooses that setting here, their choice is saved.
        QVERIFY(store.set(settings::kHwdec, QStringLiteral("no")));
        const QJsonObject again = QJsonDocument::fromJson(store.toJson()).object().value(QStringLiteral("settings")).toObject();
        QCOMPARE(again.value(QStringLiteral("video.hwdec")).toString(), QStringLiteral("no"));
    }

    void changedOnlyOnRealChanges()
    {
        SettingsStore store;
        QSignalSpy changed(&store, &SettingsStore::changed);
        QVERIFY(store.set(settings::kVolume, 100.0));
        QCOMPARE(changed.count(), 0);
        QVERIFY(store.set(settings::kVolume, 80.0));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first().at(0).toString(), settings::kVolume);
    }

    void jsonRoundTrip()
    {
        SettingsStore a;
        QVERIFY(a.set(settings::kVolume, 55.0));
        QVERIFY(a.set(settings::kSubtitleLanguage, QStringLiteral("spa")));
        QVERIFY(a.set(settings::kSubtitleSecondLanguage, QStringLiteral("eng")));
        QVERIFY(a.set(settings::kResume, false));

        SettingsStore b;
        const auto warnings = b.loadJson(a.toJson());
        QVERIFY(warnings);
        QVERIFY(warnings->isEmpty());
        QCOMPARE(b.toJson(), a.toJson());
        QCOMPARE(QJsonDocument::fromJson(a.toJson()).object().value(QStringLiteral("schemaVersion")).toInt(),
                 SettingsSchema::kVersion);
    }

    void badValuesFallBackWithWarnings()
    {
        SettingsStore store;
        const auto warnings = store.loadJson(R"({"schemaVersion":1,"settings":{
            "audio.volume": 999, "video.hwdec": "no", "old.key": 1, "playback.resume": "nope"}})");
        QVERIFY(warnings);
        QCOMPARE(warnings->size(), 3);
        QCOMPARE(store.doubleValue(settings::kVolume), 100.0);
        QCOMPARE(store.stringValue(settings::kHwdec), QStringLiteral("no"));
        QVERIFY(store.boolValue(settings::kResume));
    }

    void newerOrBrokenFilesAreRefused()
    {
        SettingsStore store;
        QCOMPARE(store.loadJson("not json").error().code, Error::Code::InvalidArgument);
        QCOMPARE(store.loadJson(R"({"schemaVersion":99,"settings":{"audio.volume":10}})").error().code,
                 Error::Code::Unsupported);
        QCOMPARE(store.doubleValue(settings::kVolume), 100.0);
    }

    void fileSavesChangesAfterADelay()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("sub/settings.json"));
        SettingsStore store;
        {
            SettingsFile file(&store, path);
            file.load(); // missing: defaults
            QVERIFY(store.set(settings::kVolume, 70.0));
            QVERIFY(store.set(settings::kVolume, 65.0));
            QTRY_VERIFY(QFile::exists(path));
        }
        SettingsStore reloaded;
        SettingsFile file(&reloaded, path);
        file.load();
        QCOMPARE(reloaded.doubleValue(settings::kVolume), 65.0);
    }

    void destructionFlushesPendingChanges()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("settings.json"));
        SettingsStore store;
        {
            SettingsFile file(&store, path);
            QVERIFY(store.set(settings::kResume, false));
        }
        QVERIFY(readFile(path).contains("\"playback.resume\": false"));
    }

    void loadingDoesNotRewriteTheFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("settings.json"));
        const QByteArray original = R"({"schemaVersion":1,"settings":{"audio.volume":30}})";
        writeFile(path, original);
        SettingsStore store;
        {
            SettingsFile file(&store, path);
            file.load();
            QCOMPARE(store.doubleValue(settings::kVolume), 30.0);
        }
        QCOMPARE(readFile(path), original);
    }

    void volumeIsRestoredAndRemembered()
    {
        SettingsStore store;
        QVERIFY(store.set(settings::kVolume, 35.0));
        FakePlayerBackend backend;
        PlayerPreferences prefs(&store, &backend);
        QCOMPARE(backend.state()->volume(), 35.0);
        backend.setVolume(80.0);
        QCOMPARE(store.doubleValue(settings::kVolume), 80.0);
    }

    void restoringDefaults()
    {
        SettingsStore store;
        QVERIFY(!store.isCustomized());
        QVERIFY(store.set(settings::kSubtitleSize, 150.0));
        QVERIFY(store.set(settings::kStayOnTop, QStringLiteral("always")));
        QVERIFY(store.set(settings::kKeyboardBindings, QStringLiteral(R"([{"input":"Q","action":null}])")));
        QVERIFY(store.set(settings::kVolume, 40.0));
        QVERIFY(store.set(settings::kSkippedUpdate, QStringLiteral("0.2.0")));
        QVERIFY(store.isCustomized(QStringLiteral("subtitleStyle")));
        QVERIFY(!store.isCustomized(QStringLiteral("video")));

        // One section: only its settings.
        store.restoreDefaults(QStringLiteral("subtitleStyle"));
        QCOMPARE(store.doubleValue(settings::kSubtitleSize), 100.0);
        QCOMPARE(store.stringValue(settings::kStayOnTop), QStringLiteral("always"));
        QVERIFY(!store.isCustomized(QStringLiteral("subtitleStyle")));

        // All: shortcuts too; what the app keeps by itself stays.
        ActionRegistry registry;
        QVERIFY(store.registerInto(registry));
        QVERIFY(registry.trigger(QStringLiteral("settings.restoreDefaults")));
        QVERIFY(!store.isCustomized());
        QVERIFY(store.stringValue(settings::kKeyboardBindings).isEmpty());
        QCOMPARE(store.doubleValue(settings::kVolume), 40.0);
        QCOMPARE(store.stringValue(settings::kSkippedUpdate), QStringLiteral("0.2.0"));
    }

    void subtitleStyleApplies()
    {
        SettingsStore store;
        FakePlayerBackend backend;
        PlayerPreferences prefs(&store, &backend);
        // The engine's own look until someone chooses.
        QCOMPARE(backend.subtitleStyles, 1);
        QVERIFY(backend.lastSubtitleStyle == SubtitleStyle{});

        QVERIFY(store.set(settings::kSubtitleSize, 130.0));
        QVERIFY(store.set(settings::kSubtitleColor, QStringLiteral("#ffe94d")));
        QVERIFY(store.set(settings::kSubtitleBorder, QStringLiteral("thick")));
        QVERIFY(store.set(settings::kSubtitleBackground, QStringLiteral("translucent")));
        QVERIFY(store.set(settings::kSubtitleRaise, 10.0));
        QVERIFY(store.set(settings::kSubtitleOverrideAss, true));
        const SubtitleStyle &s = backend.lastSubtitleStyle;
        QCOMPARE(s.scale, 1.3);
        QCOMPARE(s.color, QStringLiteral("#ffe94d"));
        QCOMPARE(s.border, 5.0);
        QCOMPARE(s.background, SubtitleStyle::Background::Translucent);
        QCOMPARE(s.raise, 10.0);
        QVERIFY(s.overrideAss);
        QCOMPARE(backend.subtitleStyles, 7); // live, one change at a time

        QVERIFY(!store.set(settings::kSubtitleSize, 500.0));   // out of range
        QVERIFY(!store.set(settings::kSubtitleColor, QStringLiteral("red")));
        QVERIFY(store.set(settings::kVolume, 50.0));
        QCOMPARE(backend.subtitleStyles, 7); // other settings leave it alone
    }

    void subtitleSizeStepsWithinItsRange()
    {
        SettingsStore store;
        FakePlayerBackend backend;
        PlayerPreferences prefs(&store, &backend);
        ActionRegistry registry;
        Osd osd;
        QVERIFY(prefs.registerInto(registry, &osd));
        QSignalSpy shown(&osd, &Osd::message);
        QVERIFY(registry.trigger(QStringLiteral("subtitles.sizeStep"), 10));
        QCOMPARE(store.doubleValue(settings::kSubtitleSize), 110.0);
        QCOMPARE(shown.last().first().toString(), QStringLiteral("Subtitle size: 110 %"));
        for (int i = 0; i < 20; ++i)
            QVERIFY(registry.trigger(QStringLiteral("subtitles.sizeStep"), -10));
        QCOMPARE(store.doubleValue(settings::kSubtitleSize), 50.0);
    }

    void subtitleLanguagesFollowTheInterface()
    {
        SettingsStore store;
        QVERIFY(store.set(settings::kUiLanguage, QStringLiteral("es")));
        QCOMPARE(subtitleLanguages(store), QStringList{QStringLiteral("spa")});
        QVERIFY(store.set(settings::kSubtitleSecondLanguage, QStringLiteral("eng")));
        QCOMPARE(subtitleLanguages(store), (QStringList{QStringLiteral("spa"), QStringLiteral("eng")}));
        QVERIFY(store.set(settings::kSubtitleLanguage, QStringLiteral("jpn")));
        QCOMPARE(subtitleLanguages(store), (QStringList{QStringLiteral("jpn"), QStringLiteral("eng")}));
        // The same twice counts once.
        QVERIFY(store.set(settings::kSubtitleSecondLanguage, QStringLiteral("jpn")));
        QCOMPARE(subtitleLanguages(store), QStringList{QStringLiteral("jpn")});
        // Only the offered languages.
        QVERIFY(!store.set(settings::kSubtitleLanguage, QStringLiteral("es")));
        QCOMPARE(trackLanguageTags({QStringLiteral("spa"), QStringLiteral("fra")}),
                 (QStringList{QStringLiteral("spa"), QStringLiteral("es"), QStringLiteral("fra"), QStringLiteral("fr"),
                              QStringLiteral("fre")}));
    }

    // Every offered language is a code the rest of the app understands.
    void offeredLanguagesAreKnownCodes()
    {
        for (const auto &[code, name] : SettingsSchema::subtitleLanguages()) {
            QVERIFY2(languageCode3(code) == code, qPrintable(code + " → " + languageCode3(code)));
            QVERIFY(!name.isEmpty());
        }
    }

    // Version 1 kept the languages as free text.
    void oldLanguageListIsMigrated_data()
    {
        QTest::addColumn<QString>("stored");
        QTest::addColumn<QString>("first");
        QTest::addColumn<QString>("second");
        QTest::newRow("two-letter") << "es" << "spa" << "";
        QTest::newRow("list") << "spa, en,es" << "spa" << "eng";
        QTest::newRow("bibliographic") << "ger,fre" << "deu" << "fra";
        QTest::newRow("unknown skipped") << "xx,ja" << "jpn" << "";
        QTest::newRow("empty") << "" << "" << "";
    }
    void oldLanguageListIsMigrated()
    {
        QFETCH(QString, stored);
        QFETCH(QString, first);
        QFETCH(QString, second);
        const QByteArray json = QStringLiteral("{\"schemaVersion\": 1, \"settings\": {\"subtitles.preferredLanguages\": \"%1\", \"audio.volume\": 70}}")
                                    .arg(stored).toUtf8();
        SettingsStore store;
        const auto warnings = store.loadJson(json);
        QVERIFY(warnings);
        QVERIFY2(warnings->isEmpty(), qPrintable(warnings->join(QStringLiteral("; "))));
        QCOMPARE(store.stringValue(settings::kSubtitleLanguage), first);
        QCOMPARE(store.stringValue(settings::kSubtitleSecondLanguage), second);
        QCOMPARE(store.doubleValue(settings::kVolume), 70.0);
    }

    void preferredSubtitlesReachThePlayerLive()
    {
        SettingsStore store;
        QVERIFY(store.set(settings::kUiLanguage, QStringLiteral("en")));
        FakePlayerBackend backend;
        PlayerPreferences prefs(&store, &backend);
        QCOMPARE(backend.preferredSubtitleLanguages(), (QStringList{QStringLiteral("eng"), QStringLiteral("en")}));
        QVERIFY(store.set(settings::kUiLanguage, QStringLiteral("es")));
        QCOMPARE(backend.preferredSubtitleLanguages(), (QStringList{QStringLiteral("spa"), QStringLiteral("es")}));
    }

    void newerFileIsNeverOverwritten()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("settings.json"));
        const QByteArray newer = R"({"schemaVersion":99,"settings":{}})";
        writeFile(path, newer);
        SettingsStore store;
        {
            SettingsFile file(&store, path);
            file.load();
            QVERIFY(file.isReadOnly());
            QVERIFY(store.set(settings::kVolume, 10.0));
        }
        QCOMPARE(readFile(path), newer);
    }
};

QTEST_GUILESS_MAIN(TestSettings)
#include "tst_settings.moc"
