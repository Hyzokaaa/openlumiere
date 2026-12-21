// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "subtitle_service.h"

#include "action_registry.h"
#include "i_player_backend.h"
#include "languages.h"
#include "osd.h"
#include "player_state.h"
#include "settings_store.h"
#include "subtitle_providers.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QLoggingCategory>
#include <QUrl>

#include <algorithm>
#include <utility>

Q_LOGGING_CATEGORY(lcSubtitles, "ol.subtitles")

namespace ol {

namespace {

QString iso639_3(const QString &code)
{
    const QLocale::Language language = QLocale::codeToLanguage(code.trimmed());
    if (language == QLocale::AnyLanguage || language == QLocale::C)
        return {};
    return QLocale::languageToCode(language, QLocale::ISO639Part3);
}

} // namespace

SubtitleService::SubtitleService(ISubtitleEngine *engine, IPlayerBackend *backend, SettingsStore *settings,
                                 Osd *osd, QString downloadDirectory, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_backend(backend)
    , m_settings(settings)
    , m_osd(osd)
    , m_downloadDirectory(std::move(downloadDirectory))
{

    connect(engine, &ISubtitleEngine::providerStatusChanged, this,
            [this](const QString &id, const ProviderStatus &status) {
                if (m_starting && id != m_searchId)
                    m_earlyStatuses[id].append(status);
                else if (accepts(id))
                    applyStatus(status);
            });
    connect(engine, &ISubtitleEngine::resultsFound, this,
            [this](const QString &id, const QList<SubtitleResult> &results) {
                if (m_starting && id != m_searchId)
                    m_earlyResults[id].append(results);
                else if (accepts(id))
                    applyResults(results);
            });
    connect(engine, &ISubtitleEngine::searchFinished, this, &SubtitleService::onSearchFinished);
    connect(engine, &ISubtitleEngine::syncFinished, this, &SubtitleService::onSyncFinished);
    connect(engine, &ISubtitleEngine::availabilityChanged, this, &SubtitleService::changed);
    // Another file: what was found belongs to the previous one.
    connect(backend->state(), &PlayerState::mediaLocationChanged, this, &SubtitleService::reset);
    // Another subtitle selected: sync follows it.
    connect(backend->state(), &PlayerState::tracksChanged, this, &SubtitleService::changed);
}

Result<void> SubtitleService::registerInto(ActionRegistry &registry)
{
    const auto local = [this] {
        const QString location = m_backend->state()->mediaLocation();
        return m_backend->state()->hasMedia() && !location.contains(QLatin1String("://"));
    };
    const QList<Action> actions{
        {QStringLiteral("subtitles.search"), QStringLiteral(QT_TR_NOOP("Search subtitles online")), [this](const QVariant &) { search(); },
         [this, local] { return local() && m_engine->isAvailable(); }},
        {QStringLiteral("subtitles.cancelSearch"), QStringLiteral(QT_TR_NOOP("Stop searching")), [this](const QVariant &) { cancel(); },
         [this] { return m_phase == Phase::Searching; }},
        // A site in or out of searches and results ("argument: its id").
        {QStringLiteral("subtitles.toggleProvider"), QStringLiteral(QT_TR_NOOP("Leave a site out")),
         [this](const QVariant &arg) {
             const QString id = arg.toString();
             if (id.isEmpty())
                 return;
             QStringList out = excludedProviders();
             if (!out.removeAll(id))
                 out << id;
             (void)m_settings->set(settings::kExcludedProviders, out.join(QLatin1Char(',')));
             Q_EMIT changed();
         },
         {}},
        {QStringLiteral("subtitles.use"), QStringLiteral(QT_TR_NOOP("Use subtitle")),
         [this](const QVariant &arg) { use(arg.toString()); },
         [this] { return !m_results.isEmpty() && m_busyResultId.isEmpty(); }},
        {QStringLiteral("subtitles.syncAudio"), QStringLiteral(QT_TR_NOOP("Sync subtitles with the audio")),
         [this](const QVariant &) { syncAudio(); }, [this] { return canSyncLoaded(); }},
    };
    for (Action a : actions) {
        a.context = staticMetaObject.className(); // titles translate live
        if (auto r = registry.add(a); !r)
            return r;
    }
    return {};
}

QString SubtitleService::selectedSubtitleFile() const
{
    for (const Track &t : m_backend->state()->tracks()) {
        if (t.type != TrackType::Subtitle || !t.selected || !t.external)
            continue;
        if (t.externalFile.startsWith(QLatin1String("file://")))
            return QUrl(t.externalFile).toLocalFile();
        return t.externalFile.contains(QLatin1String("://")) ? QString() : t.externalFile;
    }
    return {};
}

bool SubtitleService::canSyncLoaded() const
{
    return !selectedSubtitleFile().isEmpty() && m_engine->canSync() && !syncing() && m_backend->state()->hasMedia();
}

QStringList SubtitleService::searchLanguages() const
{
    return subtitleLanguages(*m_settings);
}

void SubtitleService::search()
{
    const QString video = m_backend->state()->mediaLocation();
    if (!m_engine->isAvailable()) {
        m_osd->show(tr("Online search is not installed"));
        return;
    }
    if (video.isEmpty() || video.contains(QLatin1String("://"))) {
        m_osd->show(tr("Online search needs a local file"));
        return;
    }
    SearchRequest request{video, searchLanguages(), kProviderTimeoutMs, {}};
    // The sites left out are not asked, once we know which there are.
    if (const QStringList out = excludedProviders(); !out.isEmpty() && !m_knownProviders.isEmpty()) {
        for (const QString &p : std::as_const(m_knownProviders))
            if (!out.contains(p))
                request.providers << p;
        if (request.providers.isEmpty()) {
            m_osd->show(tr("Every site is left out of the search: turn one back on"));
            return;
        }
    }
    if (m_phase == Phase::Searching && !m_searchId.isEmpty())
        m_engine->cancelSearch(m_searchId);

    const quint64 generation = ++m_generation;
    m_providers.clear();
    m_results.clear();
    m_error.clear();
    m_searchId.clear();
    m_earlyStatuses.clear();
    m_earlyResults.clear();
    m_earlyFinished.clear();
    m_starting = true;
    m_phase = Phase::Searching;
    Q_EMIT changed();


    m_engine->startSearch(request).then(this, [this, generation](const Result<QString> &id) {
        if (generation != m_generation) {
            if (id)
                m_engine->cancelSearch(*id); // superseded while starting
            return;
        }
        m_starting = false;
        if (!id) {
            m_error = id.error().message;
            finish(Phase::Failed);
            return;
        }
        m_searchId = *id;
        // Replay what arrived before we knew the id.
        for (const ProviderStatus &s : m_earlyStatuses.take(m_searchId))
            applyStatus(s);
        applyResults(m_earlyResults.take(m_searchId));
        m_earlyStatuses.clear();
        m_earlyResults.clear();
        if (m_earlyFinished.contains(m_searchId))
            onSearchFinished(m_searchId, m_earlyFinished.value(m_searchId), {});
        m_earlyFinished.clear();
    });
}

void SubtitleService::cancel()
{
    if (m_phase != Phase::Searching)
        return;
    ++m_generation;
    if (!m_searchId.isEmpty())
        m_engine->cancelSearch(m_searchId);
    m_starting = false;
    for (ProviderStatus &p : m_providers)
        if (p.state == ProviderState::Searching)
            p.state = ProviderState::Cancelled;
    finish(Phase::Finished);
}

bool SubtitleService::accepts(const QString &searchId)
{
    return !searchId.isEmpty() && searchId == m_searchId && m_phase == Phase::Searching;
}

QStringList SubtitleService::excludedProviders() const
{
    return m_settings->stringValue(settings::kExcludedProviders).split(QLatin1Char(','), Qt::SkipEmptyParts);
}

QList<SubtitleResult> SubtitleService::results() const
{
    const QStringList out = excludedProviders();
    if (out.isEmpty())
        return m_results;
    QList<SubtitleResult> kept;
    for (const SubtitleResult &r : m_results)
        if (!out.contains(r.provider))
            kept << r;
    return kept;
}

void SubtitleService::applyStatus(const ProviderStatus &status)
{
    if (!m_knownProviders.contains(status.provider))
        m_knownProviders << status.provider;
    const auto it = std::ranges::find(m_providers, status.provider, &ProviderStatus::provider);
    if (it == m_providers.end())
        m_providers.append(status);
    else
        *it = status;
    Q_EMIT changed();
}

void SubtitleService::applyResults(const QList<SubtitleResult> &results)
{
    if (results.isEmpty())
        return;
    for (const SubtitleResult &r : results)
        if (std::ranges::find(m_results, r.id, &SubtitleResult::id) == m_results.end())
            m_results.append(r);
    std::ranges::stable_sort(m_results, std::greater{}, &SubtitleResult::score);
    Q_EMIT changed();
}

void SubtitleService::onSearchFinished(const QString &searchId, bool cancelled, const QString &error)
{
    if (m_starting && searchId != m_searchId) {
        m_earlyFinished.insert(searchId, cancelled);
        return;
    }
    if (!accepts(searchId))
        return;
    // Ended by an error (the engine died): sites still at it failed with it.
    if (!error.isEmpty())
        for (ProviderStatus &p : m_providers)
            if (p.state == ProviderState::Searching) {
                p.state = ProviderState::Failed;
                p.error = error;
            }
    if (!error.isEmpty() && m_results.isEmpty()) {
        m_error = error;
        finish(Phase::Failed);
        return;
    }
    finish(Phase::Finished);
}

void SubtitleService::finish(Phase phase)
{
    m_starting = false;
    m_phase = phase;
    if (phase == Phase::Finished && results().isEmpty())
        m_osd->show(tr("No subtitles found"));
    Q_EMIT changed();
}

void SubtitleService::use(const QString &resultId)
{
    const auto it = std::ranges::find(m_results, resultId, &SubtitleResult::id);
    if (it == m_results.end() || !m_busyResultId.isEmpty())
        return;
    const QString name = it->name;
    const QString provider = it->provider;
    const QString video = m_backend->state()->mediaLocation();
    m_busyResultId = resultId;
    Q_EMIT changed();

    m_engine->download(resultId, m_downloadDirectory, video)
        .then(this, [this, video, resultId, name, provider](const Result<DownloadedSubtitle> &r) {
            m_busyResultId.clear();
            if (m_backend->state()->mediaLocation() != video) {
                Q_EMIT changed(); // another file now: do not load it there
                return;
            }
            if (!r) {
                // In words, briefly: the engine's message is for the log.
                const QString site = providerDisplayName(provider);
                const QString why = r.error().message;
                qCWarning(lcSubtitles).noquote() << "download failed:" << why;
                m_osd->show(why.contains(QLatin1String("limit"), Qt::CaseInsensitive)
                                ? tr("%1 has reached its download limit for today. Try a result from another site.").arg(site)
                                : tr("Could not download it from %1. Try another result.").arg(site));
                Q_EMIT changed();
                return;
            }
            m_loadedResultId = resultId;
            m_backend->addSubtitle(MediaSource{r->path});
            m_osd->show(tr("Subtitles: %1").arg(name));
            Q_EMIT changed();
        });
}

void SubtitleService::syncAudio()
{
    if (!canSyncLoaded())
        return;
    const QString subtitle = selectedSubtitleFile();
    // Into the download folder: the video's folder may be read-only (the
    // Flatpak only reads Videos). "x.synced.srt" synced again stays so.
    const QFileInfo fi(subtitle);
    QString base = fi.completeBaseName();
    if (base.endsWith(QLatin1String(".synced")))
        base.chop(7);
    // "English.srt" of two films must not share one synced file.
    const QString video = QFileInfo(m_backend->state()->mediaLocation()).completeBaseName();
    if (!base.startsWith(video))
        base = video + QLatin1Char('.') + base;
    const QString output = QDir(m_downloadDirectory).filePath(base + QStringLiteral(".synced.") + fi.suffix());
    m_syncStarting = true;
    m_earlySync.reset();
    const quint64 generation = ++m_syncGeneration;
    m_osd->show(tr("Syncing subtitles…"));
    Q_EMIT changed();
    m_engine->startSync(m_backend->state()->mediaLocation(), subtitle, output)
        .then(this, [this, generation](const Result<QString> &id) {
            if (generation != m_syncGeneration)
                return; // another file now
            m_syncStarting = false;
            if (!id) {
                m_osd->show(tr("Sync failed: %1").arg(id.error().message));
            } else {
                m_syncId = *id;
                if (const auto early = std::exchange(m_earlySync, std::nullopt); early && early->id == *id) {
                    onSyncFinished(early->id, early->outcome, early->path, early->error);
                    return;
                }
            }
            Q_EMIT changed();
        });
}

void SubtitleService::onSyncFinished(const QString &syncId, SyncOutcome outcome, const QString &path,
                                     const QString &error)
{
    if (m_syncStarting)
        m_earlySync = EarlySync{syncId, outcome, path, error}; // its id is still on the way
    if (syncId != m_syncId || m_syncId.isEmpty())
        return;
    m_syncId.clear();
    switch (outcome) {
    case SyncOutcome::Synced:
        if (m_backend->state()->hasMedia())
            m_backend->addSubtitle(MediaSource{path});
        m_osd->show(tr("Subtitles synced"));
        break;
    case SyncOutcome::AlreadyInSync:
        m_osd->show(tr("Subtitles were already in sync"));
        break;
    case SyncOutcome::Failed:
        m_osd->show(error.isEmpty() ? tr("Could not sync the subtitles") : tr("Sync failed: %1").arg(error));
        break;
    }
    Q_EMIT changed();
}

void SubtitleService::reset()
{
    if (m_phase == Phase::Searching && !m_searchId.isEmpty())
        m_engine->cancelSearch(m_searchId);
    ++m_generation;
    m_phase = Phase::Idle;
    m_starting = false;
    m_searchId.clear();
    m_error.clear();
    m_providers.clear();
    m_results.clear();
    m_loadedResultId.clear();
    m_syncId.clear();
    ++m_syncGeneration;
    m_syncStarting = false;
    m_earlySync.reset();
    Q_EMIT changed();
}

} // namespace ol
