// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "i_release_feed.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QXmlStreamReader>

namespace ol {

Result<QList<ReleaseInfo>> parseGitHubReleases(const QByteArray &json)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError)
        return fail(Error::Code::InvalidArgument, QStringLiteral("release list: %1").arg(error.errorString()));
    if (!doc.isArray())
        return fail(Error::Code::InvalidArgument, QStringLiteral("release list: not a list"));
    QList<ReleaseInfo> releases;
    for (const QJsonValue &value : doc.array()) {
        const QJsonObject o = value.toObject();
        ReleaseInfo r{o.value(QLatin1String("tag_name")).toString(), o.value(QLatin1String("html_url")).toString(),
                      o.value(QLatin1String("prerelease")).toBool(), o.value(QLatin1String("draft")).toBool(), {}};
        for (const QJsonValue &asset : o.value(QLatin1String("assets")).toArray()) {
            const QJsonObject a = asset.toObject();
            ReleaseAsset entry{a.value(QLatin1String("name")).toString(),
                               a.value(QLatin1String("browser_download_url")).toString()};
            if (!entry.name.isEmpty() && !entry.url.isEmpty())
                r.assets.append(entry);
        }
        r.name = o.value(QLatin1String("name")).toString();
        if (!r.tag.isEmpty())
            releases.append(r);
    }
    return releases;
}

namespace {

const QString kTagPagePrefix = QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/tag/");
const QString kDownloadPrefix = QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/download/");

// What CI publishes with a version: release files carry it in their names,
// the experimental build's do not.
QList<ReleaseAsset> publishedFiles(const QString &tag)
{
    const bool experimental = tag == QLatin1String("experimental");
    const QString prefix = experimental ? QStringLiteral("OpenLumiere-")
                                        : QStringLiteral("OpenLumiere-%1-").arg(tag.mid(1));
    QList<ReleaseAsset> files;
    for (const char *end : {"linux-x86_64.flatpak", "windows-x64-setup.exe", "windows-x64.zip", "macos-arm64.dmg"}) {
        const QString name = prefix + QLatin1String(end);
        files.append({name, kDownloadPrefix + tag + u'/' + name});
    }
    files.append({QStringLiteral("SHA256SUMS"), kDownloadPrefix + tag + QStringLiteral("/SHA256SUMS")});
    return files;
}

} // namespace

Result<QList<ReleaseInfo>> parseGitHubReleasesAtom(const QByteArray &xml)
{
    QXmlStreamReader reader(xml);
    QList<ReleaseInfo> releases;
    bool feed = false;
    while (reader.readNextStartElement()) {
        if (reader.name() == QLatin1String("feed")) {
            feed = true;
            continue; // into its children
        }
        if (reader.name() != QLatin1String("entry")) {
            reader.skipCurrentElement();
            continue;
        }
        QString title;
        QString link;
        while (reader.readNextStartElement()) {
            if (reader.name() == QLatin1String("title"))
                title = reader.readElementText().trimmed();
            else if (reader.name() == QLatin1String("link")) {
                link = reader.attributes().value(QLatin1String("href")).toString();
                reader.skipCurrentElement();
            } else
                reader.skipCurrentElement();
        }
        // Only the project's own release pages; the tag is the page's end.
        if (!link.startsWith(kTagPagePrefix))
            continue;
        const QString tag = link.mid(kTagPagePrefix.size());
        if (tag.isEmpty() || tag.contains(u'/'))
            continue;
        ReleaseInfo r{tag, link, tag == QLatin1String("experimental") || tag.contains(u'-'), false, publishedFiles(tag)};
        r.name = title;
        releases.append(r);
    }
    if (reader.hasError() || !feed)
        return fail(Error::Code::InvalidArgument,
                    QStringLiteral("release feed: %1").arg(reader.hasError() ? reader.errorString() : QStringLiteral("not a feed")));
    return releases;
}

std::optional<QByteArray> checksumFor(const QByteArray &sums, const QString &fileName)
{
    for (const QByteArray &line : sums.split('\n')) {
        // "<64 hex>  <name>" (two spaces, or " *" for binary mode).
        const QByteArray trimmed = line.trimmed();
        const qsizetype space = trimmed.indexOf(' ');
        if (space != 64)
            continue;
        QByteArray name = trimmed.mid(space).trimmed();
        if (name.startsWith('*'))
            name.remove(0, 1);
        if (QString::fromUtf8(name) == fileName)
            return trimmed.left(64).toLower();
    }
    return std::nullopt;
}

} // namespace ol
