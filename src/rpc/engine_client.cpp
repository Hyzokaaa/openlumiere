// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine_client.h"

#include "json_rpc_peer.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QLoggingCategory>
#include <QPromise>

#include <algorithm>

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX // std::min/std::max, not the windows.h macros
#include <windows.h>
#endif

Q_LOGGING_CATEGORY(lcEngine, "ol.engine")

namespace ol {

namespace {

constexpr int kProtocolVersion = 1;

template<typename T>
QFuture<Result<T>> failed(Error::Code code, const QString &message)
{
    QPromise<Result<T>> promise;
    promise.start();
    promise.addResult(fail(code, message));
    promise.finish();
    return promise.future();
}

ProviderState stateFrom(const QString &state)
{
    if (state == QLatin1String("done"))
        return ProviderState::Done;
    if (state == QLatin1String("failed"))
        return ProviderState::Failed;
    if (state == QLatin1String("timeout"))
        return ProviderState::Timeout;
    if (state == QLatin1String("cancelled"))
        return ProviderState::Cancelled;
    return ProviderState::Searching;
}

SubtitleResult resultFrom(const QJsonObject &o)
{
    SubtitleResult r;
    r.id = o.value(QStringLiteral("id")).toString();
    r.provider = o.value(QStringLiteral("provider")).toString();
    r.name = o.value(QStringLiteral("name")).toString();
    r.language = o.value(QStringLiteral("language")).toString();
    r.matchedBy = o.value(QStringLiteral("matchedBy")).toString();
    r.format = o.value(QStringLiteral("format")).toString();
    r.score = std::clamp(o.value(QStringLiteral("score")).toInt(), 0, 100);
    r.hearingImpaired = o.value(QStringLiteral("hearingImpaired")).toBool();
    return r;
}

// Pause before starting again an engine that keeps crashing.
int restartPauseMs(int crashes)
{
    return crashes <= 1 ? 0 : std::min(30000, 1000 << std::min(crashes - 2, 5));
}

} // namespace

EngineClient::EngineClient(std::optional<EngineCommand> command, Options options, QObject *parent)
    : ISubtitleEngine(parent)
    , m_command(std::move(command))
    , m_options(std::move(options))
{
    m_heartbeat.setInterval(m_options.heartbeatMs);
    connect(&m_heartbeat, &QTimer::timeout, this, &EngineClient::heartbeat);
    m_idle.setSingleShot(true);
    m_idle.setInterval(m_options.idleShutdownMs);
    connect(&m_idle, &QTimer::timeout, this, [this] {
        if (m_searchesInFlight > 0 || !m_syncsInFlight.isEmpty()) {
            m_idle.start();
            return;
        }
        qCInfo(lcEngine) << "engine idle, stopping it";
        stop();
    });
}

EngineClient::~EngineClient()
{
    stop();
}

bool EngineClient::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

qint64 EngineClient::processId() const
{
    return m_process ? m_process->processId() : 0;
}

void EngineClient::touch()
{
    m_idle.start();
}

QFuture<Result<void>> EngineClient::ensureReady()
{
    if (!m_command)
        return failed<void>(Error::Code::Unsupported, QStringLiteral("no subtitle engine installed"));
    if (m_ready && isRunning()) {
        QPromise<Result<void>> done;
        done.start();
        done.addResult(Result<void>{});
        done.finish();
        return done.future();
    }
    if (!m_starting) {
        const int pause = restartPauseMs(m_crashes);
        if (pause > 0 && m_sinceCrash.isValid() && m_sinceCrash.elapsed() < pause)
            return failed<void>(Error::Code::Engine, QStringLiteral("the subtitle engine keeps crashing; retrying soon"));
        // Keep our own reference: a synchronous start failure (Windows)
        // resolves and drops m_starting inside startProcess().
        auto starting = std::make_shared<QPromise<Result<void>>>();
        starting->start();
        m_starting = starting;
        startProcess();
        return starting->future();
    }
    return m_starting->future();
}

void EngineClient::startProcess()
{
    m_ready = false;
    m_process = new QProcess(this);
    m_process->setProgram(m_command->program);
    m_process->setArguments(m_command->arguments);
    if (!m_command->environment.isEmpty()) {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        for (const QString &entry : m_command->environment) {
            const qsizetype eq = entry.indexOf(QLatin1Char('='));
            if (eq > 0)
                env.insert(entry.left(eq), entry.mid(eq + 1));
        }
        m_process->setProcessEnvironment(env);
    }
#ifdef Q_OS_WIN
    // A console program: without this Windows would flash a console window.
    m_process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
        args->flags |= CREATE_NO_WINDOW;
    });
#endif
    QProcess *process = m_process;
    m_peer = new JsonRpcPeer([process](const QByteArray &line) { process->write(line); }, m_process);

    connect(m_peer, &JsonRpcPeer::notification, this, &EngineClient::onNotification);
    connect(m_peer, &JsonRpcPeer::protocolError, this,
            [](const QString &message) { qCWarning(lcEngine).noquote() << "protocol:" << message; });
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this, process] {
        if (process == m_process)
            m_peer->receive(process->readAllStandardOutput());
    });
    connect(m_process, &QProcess::readyReadStandardError, this, [this, process] {
        m_stderrBuffer.append(process->readAllStandardError());
        qsizetype nl;
        while ((nl = m_stderrBuffer.indexOf('\n')) >= 0) {
            qCDebug(lcEngine).noquote() << QString::fromUtf8(m_stderrBuffer.left(nl)).trimmed();
            m_stderrBuffer.remove(0, nl + 1);
        }
    });
    connect(m_process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (process == m_process && error == QProcess::FailedToStart)
            onProcessGone(QStringLiteral("cannot start %1: %2").arg(m_command->program, process->errorString()));
    });
    connect(m_process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus status) {
        if (process == m_process)
            onProcessGone(status == QProcess::CrashExit ? QStringLiteral("the subtitle engine crashed")
                                                        : QStringLiteral("the subtitle engine exited (%1)").arg(code));
    });

    qCInfo(lcEngine).noquote() << "starting" << m_command->program << m_command->arguments.join(QLatin1Char(' '));
    m_process->start();
    // On Windows a missing program fails inside start(), and onProcessGone()
    // has already cleaned up: nothing more to do with this process.
    if (process != m_process)
        return;

    QJsonObject params{{QStringLiteral("protocolVersion"), kProtocolVersion},
                       {QStringLiteral("client"), QStringLiteral("OpenLumière %1").arg(QCoreApplication::applicationVersion())},
                       {QStringLiteral("languages"), QJsonArray::fromStringList(m_options.languages)}};
    m_peer->call(QStringLiteral("initialize"), params).then(this, [this, process](const Result<QJsonValue> &r) {
        if (process == m_process)
            onInitialized(r);
    });
    QTimer::singleShot(m_options.startTimeoutMs, this, [this, process] {
        if (process == m_process && !m_ready && m_starting) {
            qCWarning(lcEngine) << "engine did not initialize in time";
            process->kill();
        }
    });
}

void EngineClient::onInitialized(const Result<QJsonValue> &result)
{
    if (!m_starting)
        return;
    auto starting = std::exchange(m_starting, nullptr);
    if (!result) {
        qCWarning(lcEngine).noquote() << "initialize failed:" << result.error().message;
        starting->addResult(std::unexpected(result.error()));
        starting->finish();
        stop();
        return;
    }
    const QJsonObject info = result->toObject();
    const QJsonObject caps = info.value(QStringLiteral("capabilities")).toObject();
    const bool canSync = caps.value(QStringLiteral("sync")).toBool();
    qCInfo(lcEngine).noquote() << "engine" << info.value(QStringLiteral("engineVersion")).toString() << "ready, sync:"
                               << canSync;
    m_ready = true;
    m_crashes = 0;
    if (canSync != m_canSync) {
        m_canSync = canSync;
        Q_EMIT availabilityChanged();
    }
    m_heartbeat.start();
    touch();
    starting->addResult(Result<void>{});
    starting->finish();
}

void EngineClient::onProcessGone(const QString &why)
{
    qCWarning(lcEngine).noquote() << why;
    const bool wasStopping = !m_process;
    m_heartbeat.stop();
    m_idle.stop();
    m_ready = false;
    if (m_peer)
        m_peer->failAll(Error{Error::Code::Engine, why});
    if (auto starting = std::exchange(m_starting, nullptr)) {
        starting->addResult(fail(Error::Code::Engine, why));
        starting->finish();
    }
    if (!wasStopping) {
        ++m_crashes;
        m_sinceCrash.start();
    }
    m_searchesInFlight = 0;
    if (m_process) {
        m_process->deleteLater();
        m_process = nullptr;
        m_peer = nullptr;
    }
    failSyncs(why);
    failSearches(why);
}

// A search the engine cannot finish any more ends here, with the reason.
void EngineClient::failSearches(const QString &why)
{
    for (const QString &id : std::exchange(m_searchIds, {}))
        Q_EMIT searchFinished(id, false, why);
}

void EngineClient::failSyncs(const QString &why)
{
    m_syncsDone.clear();
    for (const QString &id : std::exchange(m_syncsInFlight, {}))
        Q_EMIT syncFinished(id, SyncOutcome::Failed, {}, why);
}

QFuture<Result<QJsonValue>> EngineClient::request(const QString &method, const QJsonObject &params)
{
    return ensureReady().then(this, [this, method, params](const Result<void> &ready) -> QFuture<Result<QJsonValue>> {
        if (!ready)
            return failed<QJsonValue>(ready.error().code, ready.error().message);
        touch();
        return m_peer->call(method, params);
    }).unwrap();
}

QFuture<Result<QString>> EngineClient::startSearch(const SearchRequest &request)
{
    QJsonObject params{{QStringLiteral("path"), request.videoPath},
                       {QStringLiteral("languages"), QJsonArray::fromStringList(request.languages)},
                       {QStringLiteral("timeoutMs"), request.providerTimeoutMs}};
    if (!request.providers.isEmpty())
        params.insert(QStringLiteral("providers"), QJsonArray::fromStringList(request.providers));
    return this->request(QStringLiteral("search.start"), params).then(this, [this](const Result<QJsonValue> &r) -> Result<QString> {
        if (!r)
            return std::unexpected(r.error());
        ++m_searchesInFlight;
        const QString id = r->toObject().value(QStringLiteral("searchId")).toString();
        m_searchIds.append(id);
        return id;
    });
}

void EngineClient::cancelSearch(const QString &searchId)
{
    if (m_ready && m_peer)
        m_peer->call(QStringLiteral("cancel"), {{QStringLiteral("id"), searchId}});
}

QFuture<Result<DownloadedSubtitle>> EngineClient::download(const QString &resultId, const QString &directory,
                                                           const QString &videoPath)
{
    const QJsonObject params{{QStringLiteral("resultId"), resultId},
                             {QStringLiteral("directory"), directory},
                             {QStringLiteral("videoPath"), videoPath}};
    return request(QStringLiteral("download"), params).then(this, [](const Result<QJsonValue> &r) -> Result<DownloadedSubtitle> {
        if (!r)
            return std::unexpected(r.error());
        const QJsonObject o = r->toObject();
        return DownloadedSubtitle{o.value(QStringLiteral("path")).toString(), o.value(QStringLiteral("format")).toString(),
                                  o.value(QStringLiteral("language")).toString()};
    });
}

QFuture<Result<QString>> EngineClient::startSync(const QString &videoPath, const QString &subtitlePath,
                                                 const QString &outputPath)
{
    const QJsonObject params{{QStringLiteral("videoPath"), videoPath},
                             {QStringLiteral("subtitlePath"), subtitlePath},
                             {QStringLiteral("outputPath"), outputPath}};
    return request(QStringLiteral("sync.start"), params).then(this, [this](const Result<QJsonValue> &r) -> Result<QString> {
        if (!r)
            return std::unexpected(r.error());
        const QString id = r->toObject().value(QStringLiteral("syncId")).toString();
        if (!m_syncsDone.removeOne(id))
            m_syncsInFlight.append(id);
        return id;
    });
}

void EngineClient::onNotification(const QString &method, const QJsonObject &p)
{
    touch();
    if (method == QLatin1String("search.providerStatus")) {
        Q_EMIT providerStatusChanged(p.value(QStringLiteral("searchId")).toString(),
                                     ProviderStatus{p.value(QStringLiteral("provider")).toString(),
                                                    stateFrom(p.value(QStringLiteral("state")).toString()),
                                                    p.value(QStringLiteral("count")).toInt(),
                                                    p.value(QStringLiteral("error")).toString()});
    } else if (method == QLatin1String("search.result")) {
        QList<SubtitleResult> results;
        for (const QJsonValue &v : p.value(QStringLiteral("results")).toArray())
            results.append(resultFrom(v.toObject()));
        Q_EMIT resultsFound(p.value(QStringLiteral("searchId")).toString(), results);
    } else if (method == QLatin1String("search.done")) {
        m_searchesInFlight = std::max(0, m_searchesInFlight - 1);
        m_searchIds.removeOne(p.value(QStringLiteral("searchId")).toString());
        Q_EMIT searchFinished(p.value(QStringLiteral("searchId")).toString(),
                              p.value(QStringLiteral("cancelled")).toBool(), p.value(QStringLiteral("error")).toString());
    } else if (method == QLatin1String("sync.done")) {
        const QString result = p.value(QStringLiteral("result")).toString();
        const SyncOutcome outcome = result == QLatin1String("synced")  ? SyncOutcome::Synced
                                    : result == QLatin1String("inSync") ? SyncOutcome::AlreadyInSync
                                                                        : SyncOutcome::Failed;
        const QString id = p.value(QStringLiteral("syncId")).toString();
        if (!m_syncsInFlight.removeOne(id))
            m_syncsDone.append(id);
        Q_EMIT syncFinished(id, outcome, p.value(QStringLiteral("path")).toString(),
                            p.value(QStringLiteral("error")).toString());
    }
}

void EngineClient::heartbeat()
{
    if (!m_ready || !m_peer)
        return;
    QProcess *process = m_process;
    auto answered = std::make_shared<bool>(false);
    m_peer->call(QStringLiteral("ping")).then(this, [answered](const Result<QJsonValue> &) { *answered = true; });
    QTimer::singleShot(m_options.heartbeatTimeoutMs, this, [this, process, answered] {
        if (!*answered && process == m_process && m_process) {
            qCWarning(lcEngine) << "engine stopped answering, restarting it on next use";
            m_process->kill();
        }
    });
}

void EngineClient::stop()
{
    m_heartbeat.stop();
    m_idle.stop();
    if (!m_process)
        return;
    QProcess *process = std::exchange(m_process, nullptr);
    JsonRpcPeer *peer = std::exchange(m_peer, nullptr);
    m_ready = false;
    peer->failAll(Error{Error::Code::Cancelled, QStringLiteral("engine stopped")});
    if (auto starting = std::exchange(m_starting, nullptr)) {
        starting->addResult(fail(Error::Code::Cancelled, QStringLiteral("engine stopped")));
        starting->finish();
    }
    if (process->state() != QProcess::NotRunning) {
        peer->call(QStringLiteral("shutdown"));
        process->closeWriteChannel();
        // Not waitForFinished: the GUI thread never blocks. Kill it if it lingers.
        QTimer::singleShot(3000, process, [process] { process->kill(); });
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
    } else {
        process->deleteLater();
    }
    failSyncs(QStringLiteral("engine stopped"));
    failSearches(QStringLiteral("engine stopped"));
}

} // namespace ol
