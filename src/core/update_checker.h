// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app_version.h"
#include "i_release_feed.h"
#include "result.h"

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QTimer>

#include <optional>

namespace ol {

class ActionRegistry;
class IReleaseFeed;
class IUpdateInstaller;
class Osd;
class PlayerState;
class SettingsStore;

// Tells when a newer OpenLumière is out. Where the app was installed in a
// way that allows it (Windows installer or zip, Flatpak) it can also update
// itself ("updates.install": install, then quit for the new version);
// elsewhere the user downloads the new version from its page. Checks a
// little after start and once a day while open, unless turned off in
// Options. Someone on a pre-release hears of pre-releases too; someone on a
// final release only of final releases. On the experimental channel (an
// option, or a Flatpak's branch) also of the newest build of main: the
// release tagged "experimental", named "OpenLumière 0.1.0-beta.3+dev.40".
//
// A new version is announced once per run with a small prompt, never over
// a playing video: it waits for a pause or the end. "Not now" leaves only
// the title bar button; a skipped version is not announced again, except
// when the user checks by hand.
class UpdateChecker final : public QObject
{
    Q_OBJECT

public:
    static constexpr int kStartDelayMs = 5000;
    static constexpr int kIntervalMs = 24 * 60 * 60 * 1000;
    // After a check that failed (offline, GitHub refusing for a while).
    static constexpr int kRetryAfterFailureMs = 60 * 60 * 1000;

    // Waiting: the release is out but not yet installable from here; it is
    // tried again by itself every kPublishRetryMs, kPublishRetries times.
    enum class InstallStep { None, Downloading, Waiting, Failed };
    static constexpr int kPublishRetryMs = 2 * 60 * 1000;
    static constexpr int kPublishRetries = 15;
    // Handing OpenLumière Experimental to the system's installer.
    enum class ExperimentalStep { None, Opening, Opened, Failed };

    // `state` may be null (then nothing counts as playing); `installer` too
    // (then it only ever points to the release page).
    UpdateChecker(IReleaseFeed *feed, SettingsStore *settings, Osd *osd, const PlayerState *state,
                  const QString &currentVersion, IUpdateInstaller *installer = nullptr, QObject *parent = nullptr);

    // Schedules the automatic checks (when the setting allows them).
    void start(int firstDelayMs = kStartDelayMs);
    // When the next automatic check is due, in ms; -1 if none is.
    int nextCheckMs() const { return m_timer.isActive() ? m_timer.remainingTime() : -1; }
    // Tests wait less for a release to be published.
    void setPublishRetryInterval(int ms) { m_retry.setInterval(ms); }

    // Empty when there is nothing newer.
    QString availableVersion() const { return m_available ? m_available->toString() : QString(); }
    QString releasePage() const { return m_page; }
    QString currentVersion() const { return m_current ? m_current->toString() : QString(); }
    // Looking right now; the last look failed; when one last succeeded
    // (invalid: never), remembered between runs.
    bool checking() const { return m_checking; }
    bool checkFailed() const { return m_checkFailed; }
    QDateTime lastChecked() const;
    // The announcement prompt is up.
    bool promptVisible() const;
    // The new version can be installed from here ("updates.install").
    bool canInstall() const;
    InstallStep installStep() const { return m_step; }
    double installProgress() const { return m_progress; } // 0..1 while downloading

    // "updates.check", "updates.show", "updates.open", "updates.dismiss",
    // "updates.skip", "updates.install" and, where the channel is the
    // installation, "updates.installExperimental".
    Result<void> registerInto(ActionRegistry &registry);

    // The newest release worth announcing to someone on `current`; with
    // `experimental`, the experimental build and pre-releases count too.
    struct Pick
    {
        AppVersion version;
        QString page;
        QString package;   // the file `packageSuffix` names, if published
        QString checksums; // the release's SHA256SUMS, if published
    };
    // `experimentalOnly`: an app that is the experimental build (Linux) can
    // only become a newer one of those; releases are a different app.
    static std::optional<Pick> newest(const QList<ReleaseInfo> &releases, const AppVersion &current,
                                      const QString &packageSuffix = {}, bool experimental = false,
                                      bool experimentalOnly = false);
    // On the experimental channel.
    bool experimental() const;
    // The installation decides the channel (a Flatpak app), not Options.
    bool channelFixed() const;
    // A terminal command that installs OpenLumière Experimental next to
    // this app, where that is how the channel works (Flatpak).
    QString experimentalInstallCommand() const;
    ExperimentalStep experimentalStep() const { return m_experimentalStep; }

Q_SIGNALS:
    void changed();
    // The UI opens it in the browser.
    void openPageRequested(const QString &url);
    // The installer is running: the app quits so it can replace it.
    void quitRequested();

private:
    void check(bool manual);
    void setAvailable(std::optional<Pick> pick);
    void install();
    QString packageSuffix() const;
    bool enabled() const;
    void setPrompt(bool wanted, bool forced = false);

    IReleaseFeed *m_feed;
    SettingsStore *m_settings;
    Osd *m_osd;
    const PlayerState *m_state;
    std::optional<AppVersion> m_current;
    IUpdateInstaller *m_installer;
    std::optional<AppVersion> m_available;
    QString m_page;
    QString m_package;
    QString m_checksums;
    InstallStep m_step = InstallStep::None;
    double m_progress = 0.0;
    QString m_announced; // shown on screen once per version and run
    bool m_checking = false;
    bool m_checkFailed = false;
    ExperimentalStep m_experimentalStep = ExperimentalStep::None;
    bool m_promptWanted = false;
    bool m_promptForced = false; // asked for: shows even over a playing video
    QTimer m_timer;
    QTimer m_retry;   // tries the install again while Waiting
    int m_retries = 0; // of the version available
};

} // namespace ol
