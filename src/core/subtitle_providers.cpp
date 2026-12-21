// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "subtitle_providers.h"

#include <QHash>

namespace ol {

QString providerDisplayName(const QString &id)
{
    // The engine names them for machines.
    static const QHash<QString, QString> names{
        {QStringLiteral("animetosho_net"), QStringLiteral("AnimeTosho")},
        {QStringLiteral("gestdown"), QStringLiteral("Gestdown")},
        {QStringLiteral("opensubtitles"), QStringLiteral("OpenSubtitles.org")},
        {QStringLiteral("opensubtitlescom"), QStringLiteral("OpenSubtitles.com")},
        {QStringLiteral("subtis"), QStringLiteral("Subtis")},
        {QStringLiteral("subtitulamostv"), QStringLiteral("Subtitulamos")},
        {QStringLiteral("yifysubtitles"), QStringLiteral("YIFY Subtitles")},
        {QStringLiteral("subdl"), QStringLiteral("SubDL")},
        {QStringLiteral("podnapisi"), QStringLiteral("Podnapisi")},
        {QStringLiteral("addic7ed"), QStringLiteral("Addic7ed")},
    };
    return names.value(id, id);
}

} // namespace ol
