// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "update_checker.h"

#include "action_registry.h"
#include "i_release_feed.h"
#include "i_update_installer.h"
#include "osd.h"
#include "player_state.h"
#include "settings_store.h"

#include <QFuture>
#include <QPointer>
#include <QUrl>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(lcUpdates, "ol.updates")

namespace ol {

namespace {

// Only pages and files of the project's own releases are ever opened or
// downloaded.
const QString kPagePrefix = QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/");
const QString kDownloadPrefix = QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/download/");
// The one release CI replaces with every build of main.
const QString kExperimentalTag = QStringLiteral("experimental");

} // namespace

UpdateChecker::UpdateChecker(IReleaseFeed *feed, SettingsStore *settings, Osd *osd, const PlayerState *state,
                             const QString &currentVersion, IUpdateInstaller *installer, QObject *parent)
    : QObject(parent)
    , m_feed(feed)
    , m_settings(settings)
    , m_osd(osd)
    , m_state(state)
    , m_current(AppVersion::parse(currentVersion))
    , m_installer(installer)
{
    if (!m_current)
        qCWarning(lcUpdates).noquote() << "cannot read the version" << currentVersion << "- update checks are off";
    m_retry.setSingleShot(true);
    m_retry.setInterval(kPublishRetryMs);
    connect(&m_retry, &QTimer::timeout, this, &UpdateChecker::install);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_timer.start(kIntervalMs);
        if (enabled())
            check(false);
    });
    connect(m_settings, &SettingsStore::changed, this, [this](const QString &key) {
        if (key == settings::kCheckUpdates && !enabled())
            setAvailable(std::nullopt);
        else if (key == settings::kCheckUpdates)
            check(false);
        else if (key == settings::kExperimentalUpdates && enabled()) {
            setAvailable(std::nullopt);
            check(false);
        }
        else if (key == settings::kSkippedUpdate && m_available
                 && m_settings->stringValue(settings::kSkippedUpdate) == m_available->toString())
            setAvailable(std::nullopt);
    });
    // A waiting prompt shows once the video pauses or ends.
    if (m_state) {
        const auto refresh = [this] {
            if (m_promptWanted)
                Q_EMIT changed();
        };
        connect(m_state, &PlayerState::pausedChanged, this, refresh);
        connect(m_state, &PlayerState::hasMediaChanged, this, refresh);
    }
}

bool UpdateChecker::promptVisible() const
{
    const bool playing = m_state && m_state->hasMedia() && !m_state->paused();
    return m_available && m_promptWanted && (m_promptForced || !playing);
}

QDateTime UpdateChecker::lastChecked() const
{
    return QDateTime::fromString(m_settings->stringValue(settings::kLastUpdateCheck), Qt::ISODate);
}

void UpdateChecker::setPrompt(bool wanted, bool forced)
{
    if (wanted == m_promptWanted && forced == m_promptForced)
        return;
    m_promptWanted = wanted;
    m_promptForced = wanted && forced;
    Q_EMIT changed();
}

bool UpdateChecker::experimental() const
{
    if (m_installer)
        if (const auto fixed = m_installer->fixedExperimental())
            return *fixed;
    return m_settings->boolValue(settings::kExperimentalUpdates);
}

bool UpdateChecker::channelFixed() const
{
    return m_installer && m_installer->fixedExperimental().has_value();
}

QString UpdateChecker::experimentalInstallCommand() const
{
    return m_installer ? m_installer->experimentalInstallCommand() : QString();
}

bool UpdateChecker::enabled() const
{
    return m_current && m_settings->boolValue(settings::kCheckUpdates);
}

void UpdateChecker::start(int firstDelayMs)
{
    m_timer.start(firstDelayMs);
}

std::optional<UpdateChecker::Pick> UpdateChecker::newest(const QList<ReleaseInfo> &releases, const AppVersion &current,
                                                         const QString &packageSuffix, bool experimental,
                                                         bool experimentalOnly)
{
    const bool prereleases = current.isPrerelease() || experimental;
    std::optional<Pick> best;
    for (const ReleaseInfo &r : releases) {
        if (r.draft || !r.pageUrl.startsWith(kPagePrefix))
            continue;
        std::optional<AppVersion> v;
        if (r.tag == kExperimentalTag) {
            if (!experimental)
                continue;
            v = AppVersion::parse(r.name.section(u' ', -1));
            if (!v || !v->isDev())
                continue;
        } else {
            if (experimentalOnly)
                continue;
            if (r.prerelease && !prereleases)
                continue;
            v = AppVersion::parse(r.tag);
            // A tag marked final but numbered as a pre-release counts as one.
            if (!v || (v->isPrerelease() && !prereleases))
                continue;
        }
        if (*v <= current)
            continue;
        if (best && *v <= best->version)
            continue;
        best = Pick{*v, r.pageUrl, {}, {}};
        for (const ReleaseAsset &a : r.assets) {
            if (!a.url.startsWith(kDownloadPrefix))
                continue;
            if (!packageSuffix.isEmpty() && a.name.endsWith(packageSuffix))
                best->package = a.url;
            else if (a.name == QLatin1String("SHA256SUMS"))
                best->checksums = a.url;
        }
    }
    return best;
}

void UpdateChecker::check(bool manual)
{
    if (!m_current || m_checking)
        return;
    m_checking = true;
    m_checkFailed = false;
    Q_EMIT changed();
    if (manual)
        m_osd->show(tr("Checking for updates…"));
    m_feed->fetch().then(this, [this, manual](const Result<QList<ReleaseInfo>> &releases) {
        m_checking = false;
        m_checkFailed = !releases;
        if (releases)
            (void)m_settings->set(settings::kLastUpdateCheck, QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
        Q_EMIT changed();
        if (!releases) {
            qCInfo(lcUpdates).noquote() << "check failed:" << releases.error().message;
            // Sooner than tomorrow: what failed is often over within the hour.
            m_timer.start(kRetryAfterFailureMs);
            if (manual)
                m_osd->show(tr("Could not check for updates. OpenLumière will try again in a while."));
            return;
        }
        if (!manual && !enabled())
            return; // turned off while checking
        const auto pick = newest(*releases, *m_current, packageSuffix(), experimental(),
                                 channelFixed() && experimental());
        if (!pick) {
            qCInfo(lcUpdates) << "up to date";
            setAvailable(std::nullopt);
            if (manual)
                m_osd->show(tr("OpenLumière is up to date"));
            return;
        }
        const QString version = pick->version.toString();
        qCInfo(lcUpdates).noquote() << "available:" << version;
        if (!manual && m_settings->stringValue(settings::kSkippedUpdate) == version) {
            setAvailable(std::nullopt);
            return;
        }
        setAvailable(pick);
        if (manual || m_announced != version) {
            m_announced = version;
            setPrompt(true, manual);
        }
    });
}

void UpdateChecker::setAvailable(std::optional<Pick> pick)
{
    const std::optional<AppVersion> version = pick ? std::optional(pick->version) : std::nullopt;
    if (version == m_available && (!pick || pick->page == m_page))
        return;
    m_available = version;
    m_page = pick ? pick->page : QString();
    m_package = pick ? pick->package : QString();
    m_checksums = pick ? pick->checksums : QString();
    m_step = InstallStep::None;
    m_progress = 0.0;
    m_retry.stop();
    m_retries = 0;
    if (!m_available) {
        m_promptWanted = false;
        m_promptForced = false;
    }
    Q_EMIT changed();
}

QString UpdateChecker::packageSuffix() const
{
    return m_installer ? m_installer->packageSuffix() : QString();
}

bool UpdateChecker::canInstall() const
{
    if (!m_available || !m_installer)
        return false;
    if (m_installer->updatesFromRepository())
        return true;
    return !packageSuffix().isEmpty() && !m_package.isEmpty() && !m_checksums.isEmpty();
}

void UpdateChecker::install()
{
    if (!canInstall() || m_step == InstallStep::Downloading)
        return;
    m_retry.stop();
    m_step = InstallStep::Downloading;
    m_progress = 0.0;
    Q_EMIT changed();
    QPointer<UpdateChecker> self(this);
    const auto progress = [self](double value) {
        if (self && self->m_step == InstallStep::Downloading && value != self->m_progress) {
            self->m_progress = value;
            Q_EMIT self->changed();
        }
    };
    m_installer->install(QUrl(m_package), QUrl(m_checksums), progress)
        .then(this, [this](const Result<void> &done) {
            if (done) {
                qCInfo(lcUpdates) << "installer started, quitting";
                Q_EMIT quitRequested();
                return;
            }
            // Out on GitHub, not yet where it installs from: wait for it.
            if (done.error().code == Error::Code::NotFound && m_retries < kPublishRetries) {
                qCInfo(lcUpdates).noquote() << "not published yet, trying again later:" << done.error().message;
                if (m_retries++ == 0)
                    m_osd->show(tr("The new version is still being published: it will install by itself"));
                m_step = InstallStep::Waiting;
                m_retry.start();
                Q_EMIT changed();
                return;
            }
            qCWarning(lcUpdates).noquote() << "update failed:" << done.error().message;
            m_step = InstallStep::Failed;
            Q_EMIT changed();
            m_osd->show(tr("The update could not be installed"));
        });
}

Result<void> UpdateChecker::registerInto(ActionRegistry &registry)
{
    const char *context = staticMetaObject.className();
    for (auto r : {
             registry.add({QStringLiteral("updates.check"), QStringLiteral(QT_TR_NOOP("Check for updates")),
                           [this](const QVariant &) { check(true); }, [this] { return m_current.has_value(); },
                           context}),
             registry.add({QStringLiteral("updates.show"), QStringLiteral(QT_TR_NOOP("Show the new version")),
                           [this](const QVariant &) { setPrompt(true, true); },
                           [this] { return m_available.has_value(); }, context}),
             registry.add({QStringLiteral("updates.open"), QStringLiteral(QT_TR_NOOP("Download the new version")),
                           [this](const QVariant &) {
                               setPrompt(false);
                               Q_EMIT openPageRequested(m_page);
                           },
                           [this] { return m_available.has_value(); }, context}),
             registry.add({QStringLiteral("updates.dismiss"), QStringLiteral(QT_TR_NOOP("Not now")),
                           [this](const QVariant &) { setPrompt(false); }, [this] { return promptVisible(); },
                           context}),
             registry.add({QStringLiteral("updates.install"), QStringLiteral(QT_TR_NOOP("Update now")),
                           [this](const QVariant &) { install(); },
                           [this] { return canInstall() && m_step != InstallStep::Downloading; }, context}),
             registry.add({QStringLiteral("updates.installExperimental"),
                           QStringLiteral(QT_TR_NOOP("Install the experimental version")),
                           [this](const QVariant &) {
                               m_experimentalStep = ExperimentalStep::Opening;
                               Q_EMIT changed();
                               m_installer->installExperimental().then(this, [this](const Result<void> &r) {
                                   if (!r)
                                       qCWarning(lcUpdates).noquote() << "experimental version:" << r.error().message;
                                   m_experimentalStep = r ? ExperimentalStep::Opened : ExperimentalStep::Failed;
                                   Q_EMIT changed();
                               });
                           },
                           [this] {
                               return channelFixed() && !experimental() && m_experimentalStep != ExperimentalStep::Opening;
                           },
                           context}),
             registry.add({QStringLiteral("updates.skip"), QStringLiteral(QT_TR_NOOP("Skip this version")),
                           [this](const QVariant &) {
                               if (m_available)
                                   (void)m_settings->set(settings::kSkippedUpdate, m_available->toString());
                           },
                           [this] { return m_available.has_value(); }, context}),
         }) {
        if (!r)
            return r;
    }
    return {};
}

} // namespace ol
