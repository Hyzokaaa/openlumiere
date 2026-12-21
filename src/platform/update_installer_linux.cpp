// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "update_installer.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QLoggingCategory>
#include <QPointer>
#include <QPromise>
#include <QSettings>
#include <QStandardPaths>
#include <QVariantMap>

#include <memory>

#include <fcntl.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcFlatpakUpdate, "ol.installer")

namespace ol {

namespace {

const QString kService = QStringLiteral("org.freedesktop.portal.Flatpak");
const QString kPath = QStringLiteral("/org/freedesktop/portal/Flatpak");
const QString kPortal = QStringLiteral("org.freedesktop.portal.Flatpak");
const QString kMonitor = QStringLiteral("org.freedesktop.portal.Flatpak.UpdateMonitor");

// UpdateMonitor.Progress "status" values.
enum Status : uint { Running = 0, Empty = 1, Done = 2, Error = 3 };
// Spawn flag: start the newest installed version, not the running one.
constexpr uint kSpawnLatestVersion = 1u << 1;

bool insideFlatpak()
{
    return QFileInfo::exists(QStringLiteral("/.flatpak-info"));
}

// GLib bytestrings ("ay") end in a NUL byte.
QByteArray bytestring(const QString &text)
{
    QByteArray bytes = text.toUtf8();
    bytes.append('\0');
    return bytes;
}

using FdMap = QMap<uint, QDBusUnixFileDescriptor>;
using EnvMap = QMap<QString, QString>;

// One update: asks the portal for an update monitor, has it install the new
// version from the app's remote, follows its progress and then opens the
// new version. Deletes itself when finished.
class FlatpakUpdate final : public QObject
{
    Q_OBJECT

public:
    FlatpakUpdate(QStringList relaunch, QString parentWindow, std::function<void(double)> progress,
                  std::shared_ptr<QPromise<Result<void>>> promise)
        : m_relaunch(std::move(relaunch))
        , m_parentWindow(std::move(parentWindow))
        , m_progress(std::move(progress))
        , m_promise(std::move(promise))
    {
    }

    void start()
    {
        QDBusMessage create = QDBusMessage::createMethodCall(kService, kPath, kPortal,
                                                             QStringLiteral("CreateUpdateMonitor"));
        create << QVariantMap{};
        call(create, [this](const QDBusMessage &reply) {
            m_monitor = reply.arguments().value(0).value<QDBusObjectPath>().path();
            if (m_monitor.isEmpty()) {
                finish(fail(Error::Code::Engine, QStringLiteral("no update monitor")));
                return;
            }
            if (!bus().connect(kService, m_monitor, kMonitor, QStringLiteral("Progress"), this,
                               SLOT(onProgress(QVariantMap)))) {
                finish(fail(Error::Code::Engine, QStringLiteral("cannot follow the update")));
                return;
            }
            QDBusMessage update = QDBusMessage::createMethodCall(kService, m_monitor, kMonitor,
                                                                 QStringLiteral("Update"));
            // The first time, the system asks the user whether the app may
            // update itself (over this window, which must have the focus).
            update << m_parentWindow << QVariantMap{};
            call(update, [](const QDBusMessage &) {}); // progress arrives as signals
        });
    }

private Q_SLOTS:
    void onProgress(const QVariantMap &info)
    {
        const uint status = info.value(QStringLiteral("status")).toUInt();
        const uint ops = qMax(1u, info.value(QStringLiteral("n_ops")).toUInt());
        const uint op = info.value(QStringLiteral("op")).toUInt();
        const uint percent = info.value(QStringLiteral("progress")).toUInt();
        switch (status) {
        case Running:
            if (m_progress)
                m_progress(qBound(0.0, (op + percent / 100.0) / ops, 1.0));
            break;
        case Done:
            qCInfo(lcFlatpakUpdate) << "installed, opening the new version";
            relaunch();
            break;
        case Empty:
            // The release is out but its Flatpak is not in the repository yet.
            finish(fail(Error::Code::NotFound, QStringLiteral("no newer version in the Flatpak repository yet")));
            break;
        default:
            finish(fail(Error::Code::Engine,
                        QStringLiteral("update failed: %1 (%2)")
                            .arg(info.value(QStringLiteral("error_message")).toString(),
                                 info.value(QStringLiteral("error")).toString())));
            break;
        }
    }

private:
    static QDBusConnection bus() { return QDBusConnection::sessionBus(); }

    void call(const QDBusMessage &message, std::function<void(const QDBusMessage &)> then)
    {
        auto *watcher = new QDBusPendingCallWatcher(bus().asyncCall(message), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this,
                [this, then = std::move(then)](QDBusPendingCallWatcher *w) {
                    w->deleteLater();
                    const QDBusMessage reply = w->reply();
                    if (reply.type() == QDBusMessage::ErrorMessage) {
                        finish(fail(Error::Code::Engine,
                                    QStringLiteral("%1: %2").arg(reply.errorName(), reply.errorMessage())));
                        return;
                    }
                    then(reply);
                });
    }

    // Spawn(cwd, argv, fds, envs, flags, options): a new sandbox of the
    // version just installed.
    void relaunch()
    {
        QList<QByteArray> argv;
        for (const QString &arg : std::as_const(m_relaunch))
            argv << bytestring(arg);
        // Its standard input and output: the portal needs all three, or its
        // own descriptors 0-2 end up reused ("--env-fd: Cannot use reserved
        // file descriptor"). Ours where open, /dev/null otherwise.
        FdMap fds;
        const int null = ::open("/dev/null", O_RDWR | O_CLOEXEC);
        for (int fd : {STDIN_FILENO, STDOUT_FILENO, STDERR_FILENO})
            fds.insert(uint(fd), QDBusUnixFileDescriptor(fd != STDIN_FILENO && ::fcntl(fd, F_GETFD) != -1 ? fd : null));
        if (null != -1)
            ::close(null); // QDBusUnixFileDescriptor keeps its own copies
        QDBusMessage spawn = QDBusMessage::createMethodCall(kService, kPath, kPortal, QStringLiteral("Spawn"));
        spawn << bytestring(QStringLiteral("/")) << QVariant::fromValue(argv) << QVariant::fromValue(fds)
              << QVariant::fromValue(EnvMap{}) << kSpawnLatestVersion << QVariantMap{};
        call(spawn, [this](const QDBusMessage &) { finish({}); });
    }

    void finish(Result<void> result)
    {
        if (m_finished)
            return;
        m_finished = true;
        if (!result)
            qCWarning(lcFlatpakUpdate).noquote() << result.error().message;
        if (!m_monitor.isEmpty()) {
            bus().disconnect(kService, m_monitor, kMonitor, QStringLiteral("Progress"), this,
                             SLOT(onProgress(QVariantMap)));
            bus().asyncCall(QDBusMessage::createMethodCall(kService, m_monitor, kMonitor, QStringLiteral("Close")));
        }
        m_promise->addResult(std::move(result));
        m_promise->finish();
        deleteLater();
    }

    QStringList m_relaunch;
    QString m_parentWindow;
    std::function<void(double)> m_progress;
    std::shared_ptr<QPromise<Result<void>>> m_promise;
    QString m_monitor;
    bool m_finished = false;
};

class FlatpakUpdateInstaller final : public IUpdateInstaller
{
public:
    FlatpakUpdateInstaller(QStringList relaunch, std::function<QString()> parentWindow)
        : m_relaunch(std::move(relaunch))
        , m_parentWindow(std::move(parentWindow))
    {
        qDBusRegisterMetaType<QList<QByteArray>>();
        qDBusRegisterMetaType<FdMap>();
        qDBusRegisterMetaType<EnvMap>();
        // A few lines, read once at start.
        m_appId = QSettings(QStringLiteral("/.flatpak-info"), QSettings::IniFormat)
                      .value(QStringLiteral("Application/name"))
                      .toString();
    }

    QString packageSuffix() const override { return {}; }
    bool updatesFromRepository() const override { return true; }
    // OpenLumière Experimental is an app of its own ("….Devel") that gets
    // every build of main; this one updates to the releases.
    std::optional<bool> fixedExperimental() const override { return m_appId.endsWith(QLatin1String(".Devel")); }

    // Downloads the website's experimental .flatpakref and opens it with the
    // OpenURI portal: the software centre shows its install dialog.
    QFuture<Result<void>> installExperimental() override
    {
        auto promise = std::make_shared<QPromise<Result<void>>>();
        promise->start();
        const auto done = [promise](Result<void> r) {
            promise->addResult(std::move(r));
            promise->finish();
        };
        const QString parent = m_parentWindow ? m_parentWindow() : QString();
        QNetworkReply *reply = m_network.get(QNetworkRequest(QUrl(QString::fromLatin1(kExperimentalRef))));
        QObject::connect(reply, &QNetworkReply::finished, reply, [reply, done, parent] {
            reply->deleteLater();
            const QByteArray ref = reply->readAll();
            if (reply->error() != QNetworkReply::NoError || !ref.startsWith("[Flatpak Ref]") || ref.size() > 64 * 1024) {
                done(fail(Error::Code::NotFound, QStringLiteral("cannot get the experimental version: %1").arg(reply->errorString())));
                return;
            }
            // A few bytes, in the app's cache folder: the host sees it there
            // (the sandbox's /tmp is its own). Replaced each time.
            const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
            QDir().mkpath(cache);
            QFile file(QDir(cache).filePath(QStringLiteral("openlumiere-experimental.flatpakref")));
            if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(ref) != ref.size() || !file.flush()) {
                done(fail(Error::Code::Unknown, QStringLiteral("cannot keep the experimental version's file")));
                return;
            }
            const int fd = ::open(QFile::encodeName(file.fileName()).constData(), O_RDONLY | O_CLOEXEC);
            QDBusMessage open = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.portal.Desktop"),
                                                               QStringLiteral("/org/freedesktop/portal/desktop"),
                                                               QStringLiteral("org.freedesktop.portal.OpenURI"),
                                                               QStringLiteral("OpenFile"));
            open << parent << QVariant::fromValue(QDBusUnixFileDescriptor(fd)) << QVariantMap{};
            if (fd != -1)
                ::close(fd);
            auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(open));
            QObject::connect(watcher, &QDBusPendingCallWatcher::finished, watcher, [watcher, done] {
                watcher->deleteLater();
                const QDBusPendingReply<QDBusObjectPath> r = *watcher;
                if (r.isError())
                    done(fail(Error::Code::Engine, r.error().message()));
                else
                    done({});
            });
        });
        return promise->future();
    }

    QString experimentalInstallCommand() const override
    {
        return QStringLiteral("flatpak install --user %1").arg(QLatin1String(kExperimentalRef));
    }

    QFuture<Result<void>> install(const QUrl &, const QUrl &, std::function<void(double)> progress) override
    {
        auto promise = std::make_shared<QPromise<Result<void>>>();
        promise->start();
        auto *update = new FlatpakUpdate(m_relaunch, m_parentWindow ? m_parentWindow() : QString(),
                                         std::move(progress), promise);
        update->start();
        return promise->future();
    }

private:
    static constexpr const char *kExperimentalRef = "https://hyzokaaa.github.io/openlumiere/openlumiere-experimental.flatpakref";
    QNetworkAccessManager m_network;
    QString m_appId;
    QStringList m_relaunch;
    std::function<QString()> m_parentWindow;
};

class NoUpdateInstaller final : public IUpdateInstaller
{
public:
    QString packageSuffix() const override { return {}; }
    QFuture<Result<void>> install(const QUrl &, const QUrl &, std::function<void(double)>) override
    {
        return QtFuture::makeReadyValueFuture(
            Result<void>(fail(Error::Code::Unsupported, QStringLiteral("cannot install here"))));
    }
};

} // namespace

std::unique_ptr<IUpdateInstaller> createFlatpakUpdateInstaller(const QStringList &relaunch,
                                                               std::function<QString()> parentWindow)
{
    return std::make_unique<FlatpakUpdateInstaller>(relaunch, std::move(parentWindow));
}

std::unique_ptr<IUpdateInstaller> createUpdateInstaller(std::function<QString()> parentWindow)
{
    // Outside Flatpak (a development build, a distribution package) the
    // system's package manager updates it.
    if (!insideFlatpak())
        return std::make_unique<NoUpdateInstaller>();
    return createFlatpakUpdateInstaller({QStringLiteral("openlumiere"), QStringLiteral("--after-update")},
                                        std::move(parentWindow));
}

} // namespace ol

#include "update_installer_linux.moc"
