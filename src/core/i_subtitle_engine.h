// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "result.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

namespace ol {

// One subtitle found by a provider.
struct SubtitleResult
{
    QString id;        // opaque, for download()
    QString provider;
    QString name;      // release name or file name
    QString language;  // ISO 639-2, maybe with region: "spa", "spa-MX"
    QString matchedBy; // "hash" (exact file), "release" or "title"
    QString format;    // "srt", "ass"…
    int score = 0;     // 0–100
    bool hearingImpaired = false;

    friend bool operator==(const SubtitleResult &, const SubtitleResult &) = default;
};

enum class ProviderState { Searching, Done, Failed, Timeout, Cancelled };

struct ProviderStatus
{
    QString provider;
    ProviderState state = ProviderState::Searching;
    int count = 0;
    QString error;

    friend bool operator==(const ProviderStatus &, const ProviderStatus &) = default;
};

struct SearchRequest
{
    QString videoPath;
    QStringList languages; // ISO 639-2/B
    int providerTimeoutMs = 8000;
    QStringList providers; // engine ids to ask; empty: all of them
};

struct DownloadedSubtitle
{
    QString path;
    QString format;
    QString language;
};

enum class SyncOutcome { Synced, AlreadyInSync, Failed };

// Finds, downloads and re-times subtitles. Implemented by EngineClient (the
// SubHunter engine, a separate process) and by fakes in tests. Calls return
// at once; a search reports through the signals, tagged with its id.
class ISubtitleEngine : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    ~ISubtitleEngine() override = default;

    // False when there is no engine installed: the UI hides online search.
    virtual bool isAvailable() const = 0;
    // Whether sync works here (it needs ffmpeg next to the engine). An
    // engine that has not run yet counts as able: starting a sync runs it,
    // and fails if it turns out it cannot.
    virtual bool canSync() const = 0;

    // Resolves with the search id once the search has started.
    virtual QFuture<Result<QString>> startSearch(const SearchRequest &request) = 0;
    virtual void cancelSearch(const QString &searchId) = 0;
    virtual QFuture<Result<DownloadedSubtitle>> download(const QString &resultId, const QString &directory,
                                                         const QString &videoPath) = 0;
    // Resolves with the sync id; the outcome arrives through syncFinished,
    // always, also when the engine dies meanwhile.
    virtual QFuture<Result<QString>> startSync(const QString &videoPath, const QString &subtitlePath,
                                               const QString &outputPath) = 0;

Q_SIGNALS:
    void providerStatusChanged(const QString &searchId, const ol::ProviderStatus &status);
    void resultsFound(const QString &searchId, const QList<ol::SubtitleResult> &results);
    void searchFinished(const QString &searchId, bool cancelled, const QString &error);
    void syncFinished(const QString &syncId, ol::SyncOutcome outcome, const QString &path, const QString &error);
    void availabilityChanged();
};

} // namespace ol
