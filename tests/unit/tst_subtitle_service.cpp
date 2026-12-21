// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "action_registry.h"
#include "fake_player_backend.h"
#include "fake_subtitle_engine.h"
#include "osd.h"
#include "player_state.h"
#include "settings_schema.h"
#include "settings_store.h"
#include "subtitle_service.h"

#include <QSignalSpy>
#include <QTest>

#include <memory>

using namespace ol;

class TestSubtitleService : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<FakePlayerBackend> m_backend;
    std::unique_ptr<FakeSubtitleEngine> m_engine;
    std::unique_ptr<SettingsStore> m_settings;
    std::unique_ptr<Osd> m_osd;
    std::unique_ptr<SubtitleService> m_service;
    std::unique_ptr<ActionRegistry> m_registry;

    bool trigger(const char *id, const QVariant &arg = {})
    {
        return m_registry->trigger(QString::fromLatin1(id), arg).has_value();
    }
    QString lastOsd(QSignalSpy &spy) { return spy.isEmpty() ? QString() : spy.last().at(0).toString(); }
    void startSearch()
    {
        QVERIFY(trigger("subtitles.search"));
        QTRY_VERIFY(!m_engine->lastRequest().videoPath.isEmpty());
        QCoreApplication::processEvents(); // startSearch continuation
    }
    ProviderStatus status(const QString &provider)
    {
        for (const ProviderStatus &p : m_service->providers())
            if (p.provider == provider)
                return p;
        return {};
    }

private Q_SLOTS:
    void init()
    {
        m_backend = std::make_unique<FakePlayerBackend>();
        m_engine = std::make_unique<FakeSubtitleEngine>();
        m_settings = std::make_unique<SettingsStore>();
        m_osd = std::make_unique<Osd>();
        m_service = std::make_unique<SubtitleService>(m_engine.get(), m_backend.get(), m_settings.get(), m_osd.get(),
                                                      QStringLiteral("/cache/subtitles"));
        m_registry = std::make_unique<ActionRegistry>();
        QVERIFY(m_service->registerInto(*m_registry));
        m_backend->load(MediaSource{QStringLiteral("/videos/Show S01E01.mkv")});
    }

    void cleanup()
    {
        m_service.reset();
        m_registry.reset();
        m_engine.reset();
        m_backend.reset();
    }

    void searchNeedsALocalFileAndAnEngine()
    {
        m_engine->setAvailable(false);
        QVERIFY(!trigger("subtitles.search"));
        m_engine->setAvailable(true);
        m_backend->load(MediaSource{QStringLiteral("https://example.com/stream.m3u8")});
        QVERIFY(!trigger("subtitles.search"));
    }

    void languagesComeFromTheSetting()
    {
        QVERIFY(m_settings->set(settings::kSubtitleLanguage, QStringLiteral("spa")));
        QVERIFY(m_settings->set(settings::kSubtitleSecondLanguage, QStringLiteral("eng")));
        QCOMPARE(m_service->searchLanguages(), (QStringList{QStringLiteral("spa"), QStringLiteral("eng")}));
        QVERIFY(m_settings->set(settings::kSubtitleLanguage, QString()));
        QVERIFY(m_settings->set(settings::kSubtitleSecondLanguage, QString()));
        QVERIFY(!m_service->searchLanguages().isEmpty()); // system language, or English
    }

    void resultsStreamInAndAreSortedByScore()
    {
        startSearch();
        QCOMPARE(m_service->phase(), SubtitleService::Phase::Searching);
        QCOMPARE(m_engine->lastRequest().videoPath, QStringLiteral("/videos/Show S01E01.mkv"));

        m_engine->emitStatus(QStringLiteral("fast"), ProviderState::Searching);
        m_engine->emitStatus(QStringLiteral("slow"), ProviderState::Searching);
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("fast"), 71)});
        m_engine->emitStatus(QStringLiteral("fast"), ProviderState::Done, 1);
        QCOMPARE(m_service->results().size(), 1);

        m_engine->emitResults({fakeResult(QStringLiteral("s1:2"), QStringLiteral("slow"), 100),
                               fakeResult(QStringLiteral("s1:3"), QStringLiteral("slow"), 71)});
        m_engine->emitStatus(QStringLiteral("slow"), ProviderState::Done, 2);
        m_engine->emitDone();

        QCOMPARE(m_service->phase(), SubtitleService::Phase::Finished);
        const QList<SubtitleResult> r = m_service->results();
        QCOMPARE(r.size(), 3);
        QCOMPARE(r[0].id, QStringLiteral("s1:2"));
        QCOMPARE(r[1].id, QStringLiteral("s1:1")); // same score: arrival order
        QCOMPARE(status(QStringLiteral("fast")).state, ProviderState::Done);
    }

    void eventsBeforeTheIdAreNotLost()
    {
        m_engine->setDeferStart(true);
        QVERIFY(trigger("subtitles.search"));
        // The engine already reports, but our startSearch answer is not in yet.
        m_engine->emitStatus(QStringLiteral("fast"), ProviderState::Searching);
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("fast"), 90)});
        m_engine->finishStart(m_engine->lastSearchId());
        QTRY_COMPARE(m_service->results().size(), 1);
        QCOMPARE(m_service->providers().size(), 1);
    }

    void searchLastsUntilTheEngineEndsIt()
    {
        // No limit of our own: the engine gives each site its time.
        startSearch();
        QCOMPARE(m_engine->lastRequest().providerTimeoutMs, SubtitleService::kProviderTimeoutMs);
        m_engine->emitStatus(QStringLiteral("slow"), ProviderState::Searching);
        m_engine->emitStatus(QStringLiteral("fast"), ProviderState::Done, 0);
        QTest::qWait(400);
        QCOMPARE(m_service->phase(), SubtitleService::Phase::Searching);
        m_engine->emitResults({fakeResult(QStringLiteral("s1:9"), QStringLiteral("slow"), 100)});
        m_engine->emitStatus(QStringLiteral("slow"), ProviderState::Done, 1);
        m_engine->emitDone();
        QCOMPARE(m_service->phase(), SubtitleService::Phase::Finished);
        QCOMPARE(m_service->results().size(), 1);
    }

    void engineDyingEndsTheSearch()
    {
        startSearch();
        m_engine->emitStatus(QStringLiteral("slow"), ProviderState::Searching);
        m_engine->emitDone(false, QStringLiteral("the subtitle engine crashed"));
        QCOMPARE(m_service->phase(), SubtitleService::Phase::Failed);
        QCOMPARE(status(QStringLiteral("slow")).state, ProviderState::Failed);
        QCOMPARE(status(QStringLiteral("slow")).error, QStringLiteral("the subtitle engine crashed"));
    }

    void cancelStopsTheSearch()
    {
        startSearch();
        m_engine->emitStatus(QStringLiteral("slow"), ProviderState::Searching);
        QVERIFY(trigger("subtitles.cancelSearch"));
        QCOMPARE(m_service->phase(), SubtitleService::Phase::Finished);
        QCOMPARE(status(QStringLiteral("slow")).state, ProviderState::Cancelled);
        QVERIFY(m_engine->cancelled().contains(m_engine->lastSearchId()));
    }

    void startFailureIsReported()
    {
        m_engine->failNextStart(QStringLiteral("engine crashed"));
        QVERIFY(trigger("subtitles.search"));
        QTRY_COMPARE(m_service->phase(), SubtitleService::Phase::Failed);
        QCOMPARE(m_service->error(), QStringLiteral("engine crashed"));
    }

    void useDownloadsAndLoadsIntoThePlayer()
    {
        startSearch();
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("fast"), 100)});
        m_engine->emitDone();
        QSignalSpy osd(m_osd.get(), &Osd::message);

        QVERIFY(trigger("subtitles.use", QStringLiteral("s1:1")));
        QCOMPARE(m_service->busyResultId(), QStringLiteral("s1:1"));
        QVERIFY(!trigger("subtitles.use", QStringLiteral("s1:1"))); // one at a time
        m_engine->finishDownload(DownloadedSubtitle{QStringLiteral("/cache/subtitles/Show S01E01.spa.srt"),
                                                    QStringLiteral("srt"), QStringLiteral("spa")});
        QTRY_VERIFY(m_service->busyResultId().isEmpty());
        QCOMPARE(m_service->loadedResultId(), QStringLiteral("s1:1"));
        const TrackList subs = tracksOfType(m_backend->state()->tracks(), TrackType::Subtitle);
        QVERIFY(subs.last().external && subs.last().selected);
        QCOMPARE(subs.last().title, QStringLiteral("Show S01E01.spa.srt"));
        QCOMPARE(lastOsd(osd), QStringLiteral("Subtitles: Release.s1:1"));
    }

    void failedDownloadIsAnnounced()
    {
        startSearch();
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("os"), 90)});
        QSignalSpy osd(m_osd.get(), &Osd::message);
        QVERIFY(trigger("subtitles.use", QStringLiteral("s1:1")));
        m_engine->finishDownload(fail(Error::Code::Engine, QStringLiteral("download limit reached")));
        QTRY_COMPARE(lastOsd(osd), QStringLiteral("os has reached its download limit for today. Try a result from another site."));
        QVERIFY(m_service->loadedResultId().isEmpty());
    }

    void downloadFinishingAfterAFileChangeIsNotLoaded()
    {
        startSearch();
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("os"), 90)});
        QVERIFY(trigger("subtitles.use", QStringLiteral("s1:1")));
        m_backend->load(MediaSource{QStringLiteral("/videos/Other.mkv")});
        const int before = int(m_backend->state()->tracks().size());
        m_engine->finishDownload(DownloadedSubtitle{QStringLiteral("/cache/x.srt"), {}, {}});
        QTRY_VERIFY(m_service->busyResultId().isEmpty());
        QCOMPARE(int(m_backend->state()->tracks().size()), before);
    }

    void sitesCanBeLeftOut()
    {
        startSearch();
        QVERIFY(m_engine->lastRequest().providers.isEmpty()); // all of them
        m_engine->emitStatus(QStringLiteral("os"), ProviderState::Searching);
        m_engine->emitStatus(QStringLiteral("yify"), ProviderState::Searching);
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("os"), 90),
                               fakeResult(QStringLiteral("s1:2"), QStringLiteral("yify"), 80)});
        m_engine->emitDone();
        QCOMPARE(m_service->results().size(), 2);

        // Out: its results go, and it is not asked next time.
        QVERIFY(trigger("subtitles.toggleProvider", QStringLiteral("os")));
        QCOMPARE(m_service->results().size(), 1);
        QCOMPARE(m_service->results().first().provider, QStringLiteral("yify"));
        QCOMPARE(m_settings->stringValue(settings::kExcludedProviders), QStringLiteral("os"));
        startSearch();
        QCOMPARE(m_engine->lastRequest().providers, QStringList{QStringLiteral("yify")});

        // Back in.
        QVERIFY(trigger("subtitles.toggleProvider", QStringLiteral("os")));
        QVERIFY(m_service->excludedProviders().isEmpty());
    }

    void downloadErrorsSaySomethingUseful()
    {
        QSignalSpy osd(m_osd.get(), &Osd::message);
        startSearch();
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("opensubtitlescom"), 90)});
        QVERIFY(trigger("subtitles.use", QStringLiteral("s1:1")));
        m_engine->finishDownload(fail(Error::Code::Engine,
                                      QStringLiteral("opensubtitlescom: daily download limit reached (anonymous)")));
        QTRY_COMPARE(lastOsd(osd),
                     QStringLiteral("OpenSubtitles.com has reached its download limit for today. Try a result from another site."));
    }

    void newFileClearsTheSearch()
    {
        startSearch();
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("os"), 90)});
        m_backend->load(MediaSource{QStringLiteral("/videos/Next.mkv")});
        QCOMPARE(m_service->phase(), SubtitleService::Phase::Idle);
        QVERIFY(m_service->results().isEmpty());
    }

    void syncRetimesTheLoadedSubtitle()
    {
        QVERIFY(!trigger("subtitles.syncAudio")); // nothing loaded yet
        startSearch();
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("os"), 90)});
        QVERIFY(trigger("subtitles.use", QStringLiteral("s1:1")));
        m_engine->finishDownload(DownloadedSubtitle{QStringLiteral("/cache/Show.spa.srt"), {}, {}});
        QTRY_VERIFY(!m_service->loadedResultId().isEmpty());

        QSignalSpy osd(m_osd.get(), &Osd::message);
        QVERIFY(trigger("subtitles.syncAudio"));
        QTRY_VERIFY(m_service->syncing());
        QCOMPARE(m_engine->lastSyncOutput(), QStringLiteral("/cache/subtitles/Show S01E01.Show.spa.synced.srt"));
        QVERIFY(!trigger("subtitles.syncAudio")); // already syncing
        m_engine->finishSync(SyncOutcome::Synced);
        QVERIFY(!m_service->syncing());
        QCOMPARE(tracksOfType(m_backend->state()->tracks(), TrackType::Subtitle).last().title,
                 QStringLiteral("Show S01E01.Show.spa.synced.srt"));
        QCOMPARE(lastOsd(osd), QStringLiteral("Subtitles synced"));

        // The synced copy is now the selected one: syncing it again keeps the name.
        QVERIFY(trigger("subtitles.syncAudio"));
        QCOMPARE(m_engine->lastSyncOutput(), QStringLiteral("/cache/subtitles/Show S01E01.Show.spa.synced.srt"));
    }

    void syncWorksForAnyExternalSubtitle()
    {
        // Dropped in or found next to the video, not downloaded here.
        m_backend->addSubtitle(MediaSource{QStringLiteral("/videos/English.srt")});
        QVERIFY(trigger("subtitles.syncAudio"));
        QCOMPARE(m_engine->lastSyncOutput(), QStringLiteral("/cache/subtitles/Show S01E01.English.synced.srt"));
        m_engine->finishSync(SyncOutcome::AlreadyInSync);

        // One inside the video cannot be synced: the engine needs a file.
        TrackList tracks = m_backend->state()->tracks();
        for (Track &t : tracks)
            t.selected = false;
        tracks.append(Track{TrackType::Subtitle, 9, QStringLiteral("English"), {}, QStringLiteral("subrip"), true, false, {}});
        m_backend->state()->setTracks(tracks);
        QVERIFY(!trigger("subtitles.syncAudio"));
    }

    void syncIsAvailableAgainAfterAnyOutcome()
    {
        m_backend->addSubtitle(MediaSource{QStringLiteral("/videos/English.srt")});
        QSignalSpy osd(m_osd.get(), &Osd::message);

        // The outcome may come before the id.
        m_engine->finishNextSyncEarly();
        QVERIFY(trigger("subtitles.syncAudio"));
        QVERIFY(!m_service->syncing());
        QCOMPARE(lastOsd(osd), QStringLiteral("Subtitles were already in sync"));

        QVERIFY(trigger("subtitles.syncAudio"));
        m_engine->finishSync(SyncOutcome::Failed, QStringLiteral("the subtitle engine crashed"));
        QVERIFY(!m_service->syncing());
        QVERIFY(m_service->canSyncLoaded());
    }

    void syncNeedsTheEngineToSupportIt()
    {
        m_engine->setCanSync(false);
        startSearch();
        m_engine->emitResults({fakeResult(QStringLiteral("s1:1"), QStringLiteral("os"), 90)});
        QVERIFY(trigger("subtitles.use", QStringLiteral("s1:1")));
        m_engine->finishDownload(DownloadedSubtitle{QStringLiteral("/cache/a.srt"), {}, {}});
        QTRY_VERIFY(!m_service->loadedResultId().isEmpty());
        QVERIFY(!trigger("subtitles.syncAudio"));
    }
};

QTEST_GUILESS_MAIN(TestSubtitleService)
#include "tst_subtitle_service.moc"
