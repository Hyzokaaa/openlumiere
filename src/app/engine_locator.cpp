// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine_locator.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace ol {

std::optional<EngineCommand> findSubtitleEngine()
{
    if (const QString env = qEnvironmentVariable("OL_SUBTITLE_ENGINE"); !env.isEmpty()) {
        QStringList parts = QProcess::splitCommand(env);
        if (!parts.isEmpty()) {
            const QString program = parts.takeFirst();
            return EngineCommand{program, parts};
        }
    }
    const QString exe = QStringLiteral("subhunter-engine")
#ifdef Q_OS_WIN
                        + QStringLiteral(".exe")
#endif
        ;
    // Next to the executable (Windows zip, Flatpak); in Contents/Resources on
    // macOS, where code signing leaves the engine's own files alone; in
    // lib/openlumiere beside bin on Linux packages (/usr/lib/openlumiere).
    const QString appDir = QCoreApplication::applicationDirPath();
    for (const QString &dir : {appDir, appDir + QStringLiteral("/../Resources"),
                               appDir + QStringLiteral("/../lib/openlumiere")}) {
        const QString bundled = dir + QStringLiteral("/subhunter-engine/") + exe;
        if (QFileInfo(bundled).isExecutable())
            return EngineCommand{QFileInfo(bundled).canonicalFilePath(), {}};
    }
    if (const QString onPath = QStandardPaths::findExecutable(QStringLiteral("subhunter-engine")); !onPath.isEmpty())
        return EngineCommand{onPath, {}};
    return std::nullopt;
}

} // namespace ol
