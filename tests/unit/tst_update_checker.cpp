// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "action_registry.h"
#include "fake_release_feed.h"
#include "fake_update_installer.h"
#include "osd.h"
#include "player_state.h"
#include "settings_store.h"
#include "update_checker.h"

#include <QSignalSpy>
#include <QTest>

#include <memory>

using namespace ol;

class TestUpdateChecker : public QObject
{
    Q_OBJECT

    FakeReleaseFeed m_feed;
    std::unique_ptr<SettingsStore> m_settings;
    Osd m_osd;
    PlayerState m_state;
    std::unique_ptr<ActionRegistry> m_actions;
    std::unique_ptr<UpdateChecker> m_checker;
    QStringList m_messages;

    void make(const QString &current)
    {
        m_actions = std::make_unique<ActionRegistry>();
        m_checker = std::make_unique<UpdateChecker>(&m_feed, m_settings.get(), &m_osd, &m_state, current);
        QVERIFY(m_checker->registerInto(*m_actions));
    }

    static QList<ReleaseInfo> published()
    {
        return {FakeReleaseFeed::release(QStringLiteral("v0.2.0-beta.1"), true),
                FakeReleaseFeed::release(QStringLiteral("v0.1.1")),
                FakeReleaseFeed::release(QStringLiteral("v0.1.0")),
                FakeReleaseFeed::release(QStringLiteral("v0.1.0-beta.2"), true)};
    }

private Q_SLOTS:
    void init()
    {
        m_feed = FakeReleaseFeed();
        m_feed.answer = published();
        m_settings = std::make_unique<SettingsStore>();
        m_messages.clear();
        m_state.resetMedia();
        m_state.setPaused(true);
        connect(&m_osd, &Osd::message, this, [this](const QString &t) { m_messages << t; });
    }

    void cleanup()
    {
        m_checker.reset();
        disconnect(&m_osd, nullptr, this, nullptr);
    }

    void betaUsersHearOfBetas()
    {
        make(QStringLiteral("0.1.0-beta.1"));
        m_checker->start(0);
        QTRY_COMPARE(m_checker->availableVersion(), QStringLiteral("0.2.0-beta.1"));
        QCOMPARE(m_checker->releasePage(),
                 QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/tag/v0.2.0-beta.1"));
        QVERIFY(m_checker->promptVisible());
        QVERIFY(m_messages.isEmpty()); // the prompt says it
    }

    void promptWaitsWhileAVideoPlays()
    {
        m_state.setHasMedia(true);
        m_state.setPaused(false);
        make(QStringLiteral("0.1.0-beta.1"));
        QSignalSpy changed(m_checker.get(), &UpdateChecker::changed);
        m_checker->start(0);
        QTRY_VERIFY(!m_checker->availableVersion().isEmpty());
        QVERIFY(!m_checker->promptVisible());
        // Escape while playing is not for the hidden prompt.
        QVERIFY(!m_actions->info(QStringLiteral("updates.dismiss"))->enabled);
        changed.clear();
        m_state.setPaused(true);
        QVERIFY(!changed.isEmpty());
        QVERIFY(m_checker->promptVisible());
    }

    void notNowLeavesOnlyTheButton()
    {
        make(QStringLiteral("0.1.0-beta.1"));
        m_checker->start(0);
        QTRY_VERIFY(m_checker->promptVisible());
        QVERIFY(m_actions->trigger(QStringLiteral("updates.dismiss")));
        QVERIFY(!m_checker->promptVisible());
        QCOMPARE(m_checker->availableVersion(), QStringLiteral("0.2.0-beta.1"));
        // The next daily check does not bring it back.
        QVERIFY(m_actions->trigger(QStringLiteral("updates.check")));
        QTRY_VERIFY(m_checker->promptVisible()); // by hand it does
        QVERIFY(m_actions->trigger(QStringLiteral("updates.dismiss")));
        // The title bar button opens it again, even over a playing video.
        m_state.setHasMedia(true);
        m_state.setPaused(false);
        QVERIFY(m_actions->trigger(QStringLiteral("updates.show")));
        QVERIFY(m_checker->promptVisible());
    }

    void finalUsersOnlyHearOfFinals()
    {
        make(QStringLiteral("0.1.0"));
        m_checker->start(0);
        QTRY_COMPARE(m_checker->availableVersion(), QStringLiteral("0.1.1"));
    }

    void upToDateSaysNothingByItself()
    {
        make(QStringLiteral("0.2.0-beta.1"));
        m_checker->start(0);
        QTRY_COMPARE(m_feed.requests, 1);
        QTest::qWait(20);
        QVERIFY(m_checker->availableVersion().isEmpty());
        QVERIFY(m_messages.isEmpty());
        QVERIFY(!m_actions->info(QStringLiteral("updates.open"))->enabled);
    }

    void checkingByHandAlwaysAnswers()
    {
        make(QStringLiteral("0.2.0-beta.1"));
        QVERIFY(m_actions->trigger(QStringLiteral("updates.check")));
        QTRY_COMPARE(m_messages.size(), 2);
        QCOMPARE(m_messages.last(), QStringLiteral("OpenLumière is up to date"));

        m_feed.answer = fail(Error::Code::Unknown, QStringLiteral("offline"));
        QVERIFY(m_actions->trigger(QStringLiteral("updates.check")));
        QTRY_COMPARE(m_messages.size(), 4);
        QCOMPARE(m_messages.last(), QStringLiteral("Could not check for updates. OpenLumière will try again in a while."));
    }

    void failedCheckIsTriedAgainSooner()
    {
        m_feed.answer = fail(Error::Code::Unknown, QStringLiteral("403 rate limit"));
        make(QStringLiteral("0.1.0-beta.1"));
        m_checker->start(0);
        QTRY_VERIFY(m_feed.requests > 0 && !m_checker->checking());
        QVERIFY(m_checker->checkFailed());
        QVERIFY(m_checker->nextCheckMs() > 0);
        // Long timers round to whole seconds: allow one.
        QVERIFY(m_checker->nextCheckMs() <= UpdateChecker::kRetryAfterFailureMs + 1000);
        QVERIFY(m_messages.isEmpty()); // automatic: nothing on screen
    }

    void turnedOffMeansNoRequests()
    {
        QVERIFY(m_settings->set(settings::kCheckUpdates, false));
        make(QStringLiteral("0.1.0-beta.1"));
        m_checker->start(0);
        QTest::qWait(50);
        QCOMPARE(m_feed.requests, 0);
        // By hand it still works.
        QVERIFY(m_actions->trigger(QStringLiteral("updates.check")));
        QTRY_COMPARE(m_checker->availableVersion(), QStringLiteral("0.2.0-beta.1"));
    }

    void turningItOffHidesTheNotice()
    {
        make(QStringLiteral("0.1.0-beta.1"));
        m_checker->start(0);
        QTRY_VERIFY(!m_checker->availableVersion().isEmpty());
        QVERIFY(m_settings->set(settings::kCheckUpdates, false));
        QVERIFY(m_checker->availableVersion().isEmpty());
    }

    void skippedVersionIsNotAnnouncedAgain()
    {
        make(QStringLiteral("0.1.0-beta.1"));
        m_checker->start(0);
        QTRY_VERIFY(!m_checker->availableVersion().isEmpty());
        QVERIFY(m_actions->trigger(QStringLiteral("updates.skip")));
        QCOMPARE(m_settings->stringValue(settings::kSkippedUpdate), QStringLiteral("0.2.0-beta.1"));
        QVERIFY(m_checker->availableVersion().isEmpty());

        // Next start: silent.
        m_messages.clear();
        make(QStringLiteral("0.1.0-beta.1"));
        m_checker->start(0);
        QTRY_COMPARE(m_feed.requests, 2);
        QTest::qWait(20);
        QVERIFY(m_checker->availableVersion().isEmpty());
        QVERIFY(m_messages.isEmpty());

        // A still newer one is announced.
        m_feed.answer->prepend(FakeReleaseFeed::release(QStringLiteral("v0.2.0-beta.2"), true));
        QVERIFY(m_actions->trigger(QStringLiteral("updates.check")));
        QTRY_COMPARE(m_checker->availableVersion(), QStringLiteral("0.2.0-beta.2"));
    }

    void openAsksForTheReleasePage()
    {
        make(QStringLiteral("0.1.0-beta.1"));
        QSignalSpy open(m_checker.get(), &UpdateChecker::openPageRequested);
        m_checker->start(0);
        QTRY_VERIFY(!m_checker->availableVersion().isEmpty());
        QVERIFY(m_actions->trigger(QStringLiteral("updates.open")));
        QCOMPARE(open.size(), 1);
        QVERIFY(!m_checker->promptVisible());
        QCOMPARE(open.first().first().toString(), m_checker->releasePage());
    }

    void ignoresDraftsAndForeignPages()
    {
        const AppVersion current = *AppVersion::parse(u"0.1.0-beta.1");
        QList<ReleaseInfo> releases{
            {QStringLiteral("v9.0.0"), QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/tag/v9.0.0"), false, true},
            {QStringLiteral("v8.0.0"), QStringLiteral("https://example.com/releases/v8.0.0"), false, false},
            {QStringLiteral("v8.0.0"), QStringLiteral("http://github.com/Hyzokaaa/openlumiere/releases/tag/v8.0.0"), false, false},
            {QStringLiteral("nightly"), QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/tag/nightly"), false, false},
        };
        QVERIFY(!UpdateChecker::newest(releases, current));
        // Numbered as a beta but not flagged as one: still a beta.
        releases.append(FakeReleaseFeed::release(QStringLiteral("v0.3.0-beta.1")));
        QVERIFY(!UpdateChecker::newest(releases, *AppVersion::parse(u"0.1.0")));
        QCOMPARE(UpdateChecker::newest(releases, current)->version.toString(), QStringLiteral("0.3.0-beta.1"));
    }

    void installsWhereItCan()
    {
        FakeUpdateInstaller installer;
        m_feed.answer = QList<ReleaseInfo>{FakeReleaseFeed::withFiles(QStringLiteral("v0.2.0-beta.1"), true)};
        m_actions = std::make_unique<ActionRegistry>();
        m_checker = std::make_unique<UpdateChecker>(&m_feed, m_settings.get(), &m_osd, &m_state,
                                                    QStringLiteral("0.1.0-beta.1"), &installer);
        QVERIFY(m_checker->registerInto(*m_actions));
        QSignalSpy quit(m_checker.get(), &UpdateChecker::quitRequested);
        m_checker->start(0);
        QTRY_VERIFY(m_checker->canInstall());

        QVERIFY(m_actions->trigger(QStringLiteral("updates.install")));
        QCOMPARE(m_checker->installStep(), UpdateChecker::InstallStep::Downloading);
        QVERIFY(!m_actions->info(QStringLiteral("updates.install"))->enabled); // once at a time
        const QString base = QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/download/v0.2.0-beta.1/");
        QCOMPARE(installer.asked, (QList<QUrl>{QUrl(base + QStringLiteral("OpenLumiere-0.2.0-beta.1-windows-x64-setup.exe")),
                                              QUrl(base + QStringLiteral("SHA256SUMS"))}));
        installer.report(0.5);
        QCOMPARE(m_checker->installProgress(), 0.5);

        installer.finish({});
        QTRY_COMPARE(quit.size(), 1);
    }

    void flatpakUpdatesWithoutReleaseFiles()
    {
        // A Flatpak updates from its repository: the release only says that
        // a newer version is out.
        FakeUpdateInstaller flatpak;
        flatpak.suffix.clear();
        flatpak.fromRepository = true;
        m_feed.answer = QList<ReleaseInfo>{FakeReleaseFeed::release(QStringLiteral("v0.2.0-beta.1"), true)};
        m_actions = std::make_unique<ActionRegistry>();
        m_checker = std::make_unique<UpdateChecker>(&m_feed, m_settings.get(), &m_osd, &m_state,
                                                    QStringLiteral("0.1.0-beta.1"), &flatpak);
        QVERIFY(m_checker->registerInto(*m_actions));
        QSignalSpy quit(m_checker.get(), &UpdateChecker::quitRequested);
        m_checker->start(0);
        QTRY_VERIFY(m_checker->canInstall());
        QVERIFY(m_actions->trigger(QStringLiteral("updates.install")));
        QCOMPARE(flatpak.asked, (QList<QUrl>{QUrl(), QUrl()}));
        flatpak.finish({});
        QTRY_COMPARE(quit.size(), 1);
    }

    void waitsForTheReleaseToBePublished()
    {
        // The release is on GitHub before Flatpak's repository has it (and
        // its cache may lag): that is no failure, it installs by itself.
        FakeUpdateInstaller flatpak;
        flatpak.suffix.clear();
        flatpak.fromRepository = true;
        m_feed.answer = QList<ReleaseInfo>{FakeReleaseFeed::release(QStringLiteral("v0.2.0-beta.1"), true)};
        m_actions = std::make_unique<ActionRegistry>();
        m_checker = std::make_unique<UpdateChecker>(&m_feed, m_settings.get(), &m_osd, &m_state,
                                                    QStringLiteral("0.1.0-beta.1"), &flatpak);
        m_checker->setPublishRetryInterval(50);
        QVERIFY(m_checker->registerInto(*m_actions));
        QSignalSpy quit(m_checker.get(), &UpdateChecker::quitRequested);
        m_checker->start(0);
        QTRY_VERIFY(m_checker->canInstall());
        QVERIFY(m_actions->trigger(QStringLiteral("updates.install")));
        const auto notYet = [&] { flatpak.finish(fail(Error::Code::NotFound, QStringLiteral("not in the repository yet"))); };
        notYet();
        QTRY_COMPARE(m_checker->installStep(), UpdateChecker::InstallStep::Waiting);
        QCOMPARE(m_messages.last(),
                 QStringLiteral("The new version is still being published: it will install by itself"));
        // It tries again by itself, and says so only once.
        QTRY_COMPARE(flatpak.asked.size(), 4);
        notYet();
        QTRY_COMPARE(flatpak.asked.size(), 6);
        QCOMPARE(m_messages.count(QStringLiteral("The new version is still being published: it will install by itself")), 1);
        flatpak.finish({});
        QTRY_COMPARE(quit.size(), 1);
    }

    void stopsWaitingAfterAWhile()
    {
        FakeUpdateInstaller flatpak;
        flatpak.suffix.clear();
        flatpak.fromRepository = true;
        m_feed.answer = QList<ReleaseInfo>{FakeReleaseFeed::release(QStringLiteral("v0.2.0-beta.1"), true)};
        m_actions = std::make_unique<ActionRegistry>();
        m_checker = std::make_unique<UpdateChecker>(&m_feed, m_settings.get(), &m_osd, &m_state,
                                                    QStringLiteral("0.1.0-beta.1"), &flatpak);
        m_checker->setPublishRetryInterval(1);
        QVERIFY(m_checker->registerInto(*m_actions));
        m_checker->start(0);
        QTRY_VERIFY(m_checker->canInstall());
        QVERIFY(m_actions->trigger(QStringLiteral("updates.install")));
        for (int i = 0; i <= UpdateChecker::kPublishRetries; ++i) {
            QTRY_COMPARE(flatpak.asked.size(), 2 * (i + 1));
            flatpak.finish(fail(Error::Code::NotFound, QStringLiteral("not in the repository yet")));
        }
        QTRY_COMPARE(m_checker->installStep(), UpdateChecker::InstallStep::Failed);
        QCOMPARE(m_messages.last(), QStringLiteral("The update could not be installed"));
    }

    static AppVersion beta3dev40() { return *AppVersion::parse(u"0.1.0-beta.3+dev.40"); }

    void experimentalBuildsOnlyOnThatChannel()
    {
        const AppVersion beta3 = *AppVersion::parse(u"0.1.0-beta.3");
        const AppVersion final1 = *AppVersion::parse(u"0.1.0");
        const QString suffix = QStringLiteral("-windows-x64-setup.exe");
        QList<ReleaseInfo> releases{FakeReleaseFeed::experimental(QStringLiteral("0.1.0-beta.3+dev.40")),
                                    FakeReleaseFeed::withFiles(QStringLiteral("v0.1.0-beta.3"), true)};
        QVERIFY(!UpdateChecker::newest(releases, beta3, suffix));

        auto pick = UpdateChecker::newest(releases, beta3, suffix, true);
        QVERIFY(pick);
        QCOMPARE(pick->version.toString(), QStringLiteral("0.1.0-beta.3+dev.40"));
        QCOMPARE(pick->page, QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/tag/experimental"));
        QVERIFY(pick->package.endsWith(suffix));
        QVERIFY(!pick->checksums.isEmpty());

        // Already on that build, or on a newer one: nothing.
        QVERIFY(!UpdateChecker::newest(releases, *AppVersion::parse(u"0.1.0-beta.3+dev.40"), suffix, true));
        // The release that follows wins over the build before it.
        releases.prepend(FakeReleaseFeed::withFiles(QStringLiteral("v0.1.0-beta.4"), true));
        QCOMPARE(UpdateChecker::newest(releases, beta3, suffix, true)->version.toString(),
                 QStringLiteral("0.1.0-beta.4"));
        // From a final release the channel brings pre-releases too.
        QCOMPARE(UpdateChecker::newest(releases, *AppVersion::parse(u"0.0.9"), suffix, true)->version.toString(),
                 QStringLiteral("0.1.0-beta.4"));
        QVERIFY(!UpdateChecker::newest(releases, final1, suffix, true));
        // The experimental app (Linux) waits for the build that follows the
        // release: the release itself is the regular app.
        QVERIFY(!UpdateChecker::newest(releases, beta3dev40(), suffix, true, true));
        releases.prepend(FakeReleaseFeed::experimental(QStringLiteral("0.1.0-beta.4+dev.45")));
        QCOMPARE(UpdateChecker::newest(releases, beta3dev40(), suffix, true, true)->version.toString(),
                 QStringLiteral("0.1.0-beta.4+dev.45"));

        // A name without a build number is not trusted.
        QVERIFY(!UpdateChecker::newest({FakeReleaseFeed::experimental(QStringLiteral("0.2.0"))}, beta3, suffix, true));
    }

    void experimentalChannelFollowsTheOption()
    {
        m_feed.answer = QList<ReleaseInfo>{FakeReleaseFeed::experimental(QStringLiteral("0.1.0-beta.3+dev.40"))};
        make(QStringLiteral("0.1.0-beta.3"));
        QVERIFY(!m_checker->experimental());
        m_checker->start(0);
        QTRY_COMPARE(m_feed.requests, 1);
        QVERIFY(m_checker->availableVersion().isEmpty());

        QVERIFY(m_settings->set(settings::kExperimentalUpdates, true));
        QTRY_COMPARE(m_checker->availableVersion(), QStringLiteral("0.1.0-beta.3+dev.40"));

        QVERIFY(m_settings->set(settings::kExperimentalUpdates, false));
        QTRY_COMPARE(m_feed.requests, 3);
        QVERIFY(m_checker->availableVersion().isEmpty());
    }

    void flatpakBranchFixesTheChannel()
    {
        FakeUpdateInstaller flatpak;
        flatpak.fromRepository = true;
        flatpak.experimental = true;
        UpdateChecker experimental(&m_feed, m_settings.get(), &m_osd, &m_state, QStringLiteral("0.1.0"), &flatpak);
        QVERIFY(experimental.experimental()); // the option is off

        flatpak.experimental = false;
        QVERIFY(m_settings->set(settings::kExperimentalUpdates, true));
        QVERIFY(!experimental.experimental());
    }

    void remembersWhenItLastLooked()
    {
        make(QStringLiteral("0.2.0"));
        QVERIFY(!m_checker->lastChecked().isValid());
        const auto good = m_feed.answer;

        m_feed.answer = fail(Error::Code::Timeout, QStringLiteral("no network"));
        QVERIFY(m_actions->trigger(QStringLiteral("updates.check")));
        QTRY_VERIFY(!m_checker->checking());
        QVERIFY(m_checker->checkFailed());
        QVERIFY(!m_checker->lastChecked().isValid()); // it saw nothing

        m_feed.answer = good;
        QVERIFY(m_actions->trigger(QStringLiteral("updates.check")));
        QTRY_VERIFY(!m_checker->checking());
        QVERIFY(!m_checker->checkFailed());
        QVERIFY(qAbs(m_checker->lastChecked().secsTo(QDateTime::currentDateTimeUtc())) < 60);
        // Kept for the next run.
        make(QStringLiteral("0.2.0"));
        QVERIFY(m_checker->lastChecked().isValid());
    }

    void flatpakInstallsTheExperimentalVersionApart()
    {
        FakeUpdateInstaller flatpak;
        flatpak.fromRepository = true;
        flatpak.experimental = false;
        m_actions = std::make_unique<ActionRegistry>();
        m_checker = std::make_unique<UpdateChecker>(&m_feed, m_settings.get(), &m_osd, &m_state,
                                                    QStringLiteral("0.1.0-beta.4"), &flatpak);
        QVERIFY(m_checker->registerInto(*m_actions));
        QVERIFY(m_checker->channelFixed());
        QVERIFY(m_actions->trigger(QStringLiteral("updates.installExperimental")));
        QCOMPARE(flatpak.experimentalInstalls, 1);
        QTRY_COMPARE(m_checker->experimentalStep(), UpdateChecker::ExperimentalStep::Opened);

        // Already the experimental one, or a channel that is an option: no.
        flatpak.experimental = true;
        QVERIFY(!m_actions->info(QStringLiteral("updates.installExperimental"))->enabled);
        FakeUpdateInstaller windows;
        UpdateChecker option(&m_feed, m_settings.get(), &m_osd, &m_state, QStringLiteral("0.1.0-beta.4"), &windows);
        ActionRegistry registry;
        QVERIFY(option.registerInto(registry));
        QVERIFY(!option.channelFixed());
        QVERIFY(!registry.info(QStringLiteral("updates.installExperimental"))->enabled);
    }

    void failedInstallLeavesTheDownloadPage()
    {
        FakeUpdateInstaller installer;
        m_feed.answer = QList<ReleaseInfo>{FakeReleaseFeed::withFiles(QStringLiteral("v0.2.0-beta.1"), true)};
        m_actions = std::make_unique<ActionRegistry>();
        m_checker = std::make_unique<UpdateChecker>(&m_feed, m_settings.get(), &m_osd, &m_state,
                                                    QStringLiteral("0.1.0-beta.1"), &installer);
        QVERIFY(m_checker->registerInto(*m_actions));
        QSignalSpy quit(m_checker.get(), &UpdateChecker::quitRequested);
        m_checker->start(0);
        QTRY_VERIFY(m_checker->canInstall());
        QVERIFY(m_actions->trigger(QStringLiteral("updates.install")));
        installer.finish(fail(Error::Code::InvalidArgument, QStringLiteral("checksum mismatch")));
        QTRY_COMPARE(m_checker->installStep(), UpdateChecker::InstallStep::Failed);
        QCOMPARE(quit.size(), 0);
        QCOMPARE(m_messages.last(), QStringLiteral("The update could not be installed"));
        QVERIFY(m_actions->info(QStringLiteral("updates.open"))->enabled); // by hand, then
        QVERIFY(m_actions->info(QStringLiteral("updates.install"))->enabled); // or try again
    }

    void noInstallWithoutTheFiles()
    {
        // Portable copy or another system: nothing it can install.
        FakeUpdateInstaller portable;
        portable.suffix.clear();
        m_feed.answer = QList<ReleaseInfo>{FakeReleaseFeed::withFiles(QStringLiteral("v0.2.0-beta.1"), true)};
        m_actions = std::make_unique<ActionRegistry>();
        m_checker = std::make_unique<UpdateChecker>(&m_feed, m_settings.get(), &m_osd, &m_state,
                                                    QStringLiteral("0.1.0-beta.1"), &portable);
        QVERIFY(m_checker->registerInto(*m_actions));
        m_checker->start(0);
        QTRY_VERIFY(!m_checker->availableVersion().isEmpty());
        QVERIFY(!m_checker->canInstall());
        QVERIFY(!m_actions->info(QStringLiteral("updates.install"))->enabled);

        // A release without the installer, or with files from elsewhere.
        ReleaseInfo odd = FakeReleaseFeed::release(QStringLiteral("v0.3.0-beta.1"), true);
        odd.assets = {{QStringLiteral("OpenLumiere-0.3.0-beta.1-windows-x64-setup.exe"),
                       QStringLiteral("https://example.com/OpenLumiere-0.3.0-beta.1-windows-x64-setup.exe")},
                      {QStringLiteral("SHA256SUMS"), QStringLiteral("https://example.com/SHA256SUMS")}};
        const auto pick = UpdateChecker::newest({odd}, *AppVersion::parse(u"0.1.0-beta.1"),
                                                QStringLiteral("-windows-x64-setup.exe"));
        QVERIFY(pick && pick->package.isEmpty() && pick->checksums.isEmpty());
    }

    void unreadableOwnVersionNeverChecks()
    {
        make(QStringLiteral("dev"));
        m_checker->start(0);
        QTest::qWait(50);
        QCOMPARE(m_feed.requests, 0);
        QVERIFY(!m_actions->info(QStringLiteral("updates.check"))->enabled);
    }
};

QTEST_GUILESS_MAIN(TestUpdateChecker)
#include "tst_update_checker.moc"
