// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fake_player_backend.h"
#include "player_state.h"
#include "player_vm.h"

#include <QSignalSpy>
#include <QFileInfo>
#include <QTest>

using namespace ol;

class TestPlayerVm : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void subtitleFilesAreNamedByLanguage_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("label");
        QTest::newRow("downloaded") << "/data/subtitles/02. Show [T4TSA.cc].spa-MX.srt" << "Spanish (México)";
        QTest::newRow("synced") << "/data/subtitles/02. Show [T4TSA.cc].spa-MX.synced.srt" << "Spanish (México) · synced";
        QTest::newRow("two letters") << "/videos/Film.en.forced.srt" << "English · forced";
        QTest::newRow("deaf") << "/videos/Film.eng.sdh.srt" << "English · for the deaf";
        QTest::newRow("no language") << "/videos/Film.srt" << "Film.srt";
    }
    void subtitleFilesAreNamedByLanguage()
    {
        QFETCH(QString, file);
        QFETCH(QString, label);
        Track t{TrackType::Subtitle, 3, QFileInfo(file).fileName(), {}, QStringLiteral("subrip"), true, true, file};
        QCOMPARE(trackLabel(t), label);
    }

    void openLoadsMediaAndMirrorsState()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);
        QSignalSpy hasMedia(&vm, &PlayerVm::hasMediaChanged);
        QSignalSpy loaded(&vm, &PlayerVm::fileLoaded);

        backend.load(MediaSource{QStringLiteral("/videos/movie.mkv")});

        QVERIFY(vm.hasMedia());
        QCOMPARE(hasMedia.count(), 1);
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(vm.title(), QStringLiteral("movie")); // the file name, not the stored title
        QCOMPARE(vm.duration(), FakePlayerBackend::kDuration);
        QVERIFY(vm.error().isEmpty());
    }

    void failedLoadSetsError()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);

        backend.load(MediaSource{QStringLiteral("/videos/missing.mkv")});

        QCOMPARE(vm.error(), QStringLiteral("loading failed"));
        QVERIFY(!vm.hasMedia());
    }

    void nextLoadClearsError()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);
        backend.load(MediaSource{QStringLiteral("/videos/missing.mkv")});
        QVERIFY(!vm.error().isEmpty());

        backend.load(MediaSource{QStringLiteral("/videos/ok.mkv")});

        QVERIFY(vm.error().isEmpty());
    }

    void tracksAreListedAndNamed()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);
        QSignalSpy tracks(&vm, &PlayerVm::tracksChanged);
        backend.state()->setTracks({
            Track{TrackType::Audio, 2, {}, QStringLiteral("jpn"), QStringLiteral("aac"), true, false},
            Track{TrackType::Audio, 1, QStringLiteral("Commentary"), QStringLiteral("eng"), QStringLiteral("aac"), false, false},
            Track{TrackType::Subtitle, 1, {}, QStringLiteral("spa"), QStringLiteral("ass"), false, false},
        });

        QCOMPARE(tracks.count(), 1);
        const QVariantList audio = vm.audioTracks();
        QCOMPARE(audio.size(), 2);
        QCOMPARE(audio[0].toMap().value(QStringLiteral("label")).toString(), QStringLiteral("English · Commentary"));
        QCOMPARE(audio[1].toMap().value(QStringLiteral("shortName")).toString(), QStringLiteral("JA"));
        QCOMPARE(vm.audioShortName(), QStringLiteral("JA"));
        QVERIFY(!vm.subtitleSelected());
        QVERIFY(vm.subtitleShortName().isEmpty());

        backend.selectTrack(TrackType::Subtitle, 1);
        QVERIFY(vm.subtitleSelected());
        QCOMPARE(vm.subtitleShortName(), QStringLiteral("ES"));
    }

    void audioSettingsAreMirrored()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);
        QSignalSpy volume(&vm, &PlayerVm::volumeChanged);
        QSignalSpy delay(&vm, &PlayerVm::subtitleDelayChanged);
        backend.setVolume(40.0);
        backend.setSubtitleDelay(0.25);
        QCOMPARE(vm.volume(), 40.0);
        QCOMPARE(vm.subtitleDelay(), 0.25);
        QCOMPARE(volume.count(), 1);
        QCOMPARE(delay.count(), 1);
        QCOMPARE(vm.maxVolume(), IPlayerBackend::kMaxVolume);
    }

    void positionFollowsPlayback()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);
        QSignalSpy eof(&vm, &PlayerVm::endOfFile);
        backend.load(MediaSource{QStringLiteral("/videos/movie.mkv")});

        backend.advance(10.0);
        QCOMPARE(vm.position(), 10.0);
        backend.advance(FakePlayerBackend::kDuration);
        QCOMPARE(vm.position(), FakePlayerBackend::kDuration);
        QCOMPARE(eof.count(), 1);
    }

    void stopClearsMedia()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);
        backend.load(MediaSource{QStringLiteral("/videos/movie.mkv")});

        backend.stop();

        QVERIFY(!vm.hasMedia());
        QCOMPARE(vm.duration(), 0.0);
    }

    void statsReflectVideoInfo()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);
        QSignalSpy stats(&vm, &PlayerVm::statsChanged);

        backend.state()->setHwdecCurrent(QStringLiteral("vaapi"));
        backend.state()->setVideoWidth(1280);

        QCOMPARE(stats.count(), 2);
        QCOMPARE(vm.stats().value(QStringLiteral("hwdec")).toString(), QStringLiteral("vaapi"));
        QCOMPARE(vm.stats().value(QStringLiteral("width")).toInt(), 1280);
    }

    void engineIsTheBackend()
    {
        FakePlayerBackend backend;
        PlayerVm vm(&backend);
        QCOMPARE(vm.engine(), &backend);
    }
};

QTEST_GUILESS_MAIN(TestPlayerVm)
#include "tst_player_vm.moc"
