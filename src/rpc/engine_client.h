// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "i_subtitle_engine.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QStringList>
#include <QTimer>

#include <memory>
#include <optional>

namespace ol {

class JsonRpcPeer;

// How to start the engine process.
struct EngineCommand
{
    QString program;
    QStringList arguments;
    // Extra variables for the engine ("NAME=value"), on top of ours.
    QStringList environment;
};

// ISubtitleEngine on top of the SubHunter engine (a separate GPL process,
// see its PROTOCOL.md), supervised:
// - started on first use, and initialized before any other call;
// - pinged while running; an engine that stops answering is restarted;
// - a crash fails the calls in flight; the next call starts it again, after
//   a growing pause if it keeps crashing;
// - stopped after a while without use.
class EngineClient final : public ISubtitleEngine
{
    Q_OBJECT

public:
    struct Options
    {
        int heartbeatMs = 30000;
        int heartbeatTimeoutMs = 10000;
        int idleShutdownMs = 5 * 60 * 1000;
        int startTimeoutMs = 20000;
        QStringList languages{QStringLiteral("eng")}; // initialize default
    };

    // No command: no engine installed (isAvailable() is false).
    EngineClient(std::optional<EngineCommand> command, Options options, QObject *parent = nullptr);
    explicit EngineClient(std::optional<EngineCommand> command, QObject *parent = nullptr)
        : EngineClient(std::move(command), Options{}, parent)
    {
    }
    ~EngineClient() override;

    bool isAvailable() const override { return m_command.has_value(); }
    bool canSync() const override { return isAvailable() && m_canSync; }
    QFuture<Result<QString>> startSearch(const SearchRequest &request) override;
    void cancelSearch(const QString &searchId) override;
    QFuture<Result<DownloadedSubtitle>> download(const QString &resultId, const QString &directory,
                                                 const QString &videoPath) override;
    QFuture<Result<QString>> startSync(const QString &videoPath, const QString &subtitlePath,
                                       const QString &outputPath) override;

    // Starts and initializes the engine now (self-test, diagnostics).
    QFuture<Result<void>> warmUp() { return ensureReady(); }

    bool isRunning() const;
    // Process id, for tests that kill it.
    qint64 processId() const;

private:
    // Resolves when the engine is running and initialized.
    QFuture<Result<void>> ensureReady();
    QFuture<Result<QJsonValue>> request(const QString &method, const QJsonObject &params);
    void startProcess();
    void onInitialized(const Result<QJsonValue> &result);
    void onProcessGone(const QString &why);
    void onNotification(const QString &method, const QJsonObject &params);
    void failSyncs(const QString &why);
    void failSearches(const QString &why);
    void heartbeat();
    void touch();
    void stop();

    std::optional<EngineCommand> m_command;
    Options m_options;
    QProcess *m_process = nullptr;
    JsonRpcPeer *m_peer = nullptr;
    bool m_ready = false;
    bool m_canSync = true; // until the engine says otherwise
    std::shared_ptr<QPromise<Result<void>>> m_starting; // while starting
    QByteArray m_stderrBuffer;

    QTimer m_heartbeat;
    QTimer m_idle;
    int m_searchesInFlight = 0;
    QStringList m_syncsInFlight;
    QStringList m_searchIds; // started and not yet done
    QStringList m_syncsDone; // finished before their id was handed out
    int m_crashes = 0;          // consecutive, for the restart pause
    QElapsedTimer m_sinceCrash;
};

} // namespace ol
