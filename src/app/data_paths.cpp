// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "data_paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace ol {

bool isPortable()
{
    return QFileInfo::exists(QCoreApplication::applicationDirPath() + QStringLiteral("/portable.flag"));
}

QString dataDirectory()
{
    const QString dir = isPortable()
                            ? QCoreApplication::applicationDirPath() + QStringLiteral("/data")
                            : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dir);
    return dir;
}

bool adoptRegularData(const QString &dataDir)
{
    // First run only: no settings of its own yet.
    if (!QStringLiteral(OL_APP_ID).endsWith(QLatin1String(".Devel"))
        || QFileInfo::exists(dataDir + QStringLiteral("/settings.json")))
        return false;
    // The regular Flatpak's data folder, readable through the manifest.
    const QDir regular(QDir::homePath() + QStringLiteral("/.var/app/io.github.hyzokaaa.OpenLumiere/data/OpenLumiere/OpenLumiere"));
    if (!regular.exists(QStringLiteral("settings.json")))
        return false;
    // The history with its write-ahead log, so its latest changes come too
    // (the shared-memory index is rebuilt).
    for (const char *name : {"history.sqlite", "history.sqlite-wal"}) {
        const QString file = QString::fromLatin1(name);
        QFile::remove(QDir(dataDir).filePath(file));
        if (regular.exists(file))
            QFile::copy(regular.filePath(file), QDir(dataDir).filePath(file));
    }
    QFile::remove(QDir(dataDir).filePath(QStringLiteral("history.sqlite-shm")));
    return QFile::copy(regular.filePath(QStringLiteral("settings.json")), QDir(dataDir).filePath(QStringLiteral("settings.json")));
}

} // namespace ol
