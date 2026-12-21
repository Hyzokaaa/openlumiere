// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "i_subtitle_engine.h"
#include "result.h"

#include <QHash>
#include <QObject>

#include <optional>

namespace ol {

class ActionRegistry;
class IPlayerBackend;
class Osd;
class SettingsStore;

// Online subtitles for what is playing: one search at a time, results as
// they arrive (the engine limits each site's time, and reports a search it
// cannot finish), then download → load into the player, and optional
// re-timing.
class SubtitleService final : public QObject
{
    Q_OBJECT

public:
    enum class Phase { Idle, Searching, Finished, Failed };
    // What each site gets (the engine enforces it). Generous: results show
    // as each site answers, and some are slow (AnimeTosho fetches the
    // release's files). The search ends when the engine says so, or dies.
    static constexpr int kProviderTimeoutMs = 60000;

    SubtitleService(ISubtitleEngine *engine, IPlayerBackend *backend, SettingsStore *settings, Osd *osd,
                    QString downloadDirectory, QObject *parent = nullptr);

    // subtitles.search, subtitles.cancelSearch, subtitles.use (arg: result
    // id), subtitles.syncAudio.
    Result<void> registerInto(ActionRegistry &registry);

    Phase phase() const { return m_phase; }
    QString error() const { return m_error; }
    // In the order providers were reported.
    QList<ProviderStatus> providers() const { return m_providers; }
    // Best score first; equal scores keep arrival order.
    // Results of the sites not left out.
    QList<SubtitleResult> results() const;
    // Sites left out of searches and of the results (settings, by engine id).
    QStringList excludedProviders() const;
    QString busyResultId() const { return m_busyResultId; }
    QString loadedResultId() const { return m_loadedResultId; }
    bool syncing() const { return !m_syncId.isEmpty() || m_syncStarting; }
    // The selected subtitle can be synced: an external file (downloaded,
    // dropped, or found next to the video), not one inside the video.
    bool canSyncLoaded() const;
    bool isAvailable() const { return m_engine->isAvailable(); }

    // ISO 639-3 codes to search: the subtitle language setting, else the
    // interface language.
    QStringList searchLanguages() const;

Q_SIGNALS:
    void changed();

private:
    QString selectedSubtitleFile() const;
    void search();
    void cancel();
    void use(const QString &resultId);
    void syncAudio();
    void reset();
    void finish(Phase phase);
    bool accepts(const QString &searchId);
    void applyStatus(const ProviderStatus &status);
    void applyResults(const QList<SubtitleResult> &results);
    void onSearchFinished(const QString &searchId, bool cancelled, const QString &error);
    void onSyncFinished(const QString &syncId, SyncOutcome outcome, const QString &path, const QString &error);

    ISubtitleEngine *m_engine;
    IPlayerBackend *m_backend;
    SettingsStore *m_settings;
    Osd *m_osd;
    QString m_downloadDirectory;

    quint64 m_generation = 0;  // bumped per search and per media change
    Phase m_phase = Phase::Idle;
    QString m_error;
    QString m_searchId;
    bool m_starting = false;   // startSearch sent, id not known yet
    // Events that raced ahead of the startSearch answer, by search id.
    QHash<QString, QList<ProviderStatus>> m_earlyStatuses;
    QHash<QString, QList<SubtitleResult>> m_earlyResults;
    QHash<QString, bool> m_earlyFinished;
    QList<ProviderStatus> m_providers;
    QList<SubtitleResult> m_results;
    QStringList m_knownProviders; // every site the engine reported, this run

    QString m_busyResultId;
    QString m_loadedResultId;
    QString m_syncId;
    bool m_syncStarting = false;
    quint64 m_syncGeneration = 0; // another file or sync: old answers do not count
    struct EarlySync
    {
        QString id;
        SyncOutcome outcome;
        QString path;
        QString error;
    };
    std::optional<EarlySync> m_earlySync; // the outcome came before the id
};

} // namespace ol
