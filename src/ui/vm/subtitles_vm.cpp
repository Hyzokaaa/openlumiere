// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "subtitles_vm.h"

#include "settings_schema.h"
#include "subtitle_service.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>

#include <algorithm>

namespace ol {

namespace {

// The sites as people know them (the engine names them for machines).
QString providerName(const QString &id)
{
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

// "spa-MX" → "Español (México)": the languages Options offers, by name.
QString languageText(const QString &code)
{
    const QString base = code.section(QLatin1Char('-'), 0, 0).toLower();
    const auto &all = SettingsSchema::subtitleLanguages();
    QLocale::Language language = QLocale::codeToLanguage(base);
    QString name;
    for (const auto &[code3, native] : all)
        if (code3 == base || (language != QLocale::AnyLanguage && QLocale::codeToLanguage(code3) == language))
            name = native;
    if (name.isEmpty())
        return code;
    const QString region = code.section(QLatin1Char('-'), 1, 1).toUpper();
    if (const QLocale::Territory where = QLocale::codeToTerritory(region); !region.isEmpty() && where != QLocale::AnyTerritory)
        name += QStringLiteral(" (%1)").arg(QLocale(language, where).nativeTerritoryName());
    return name;
}

QString stateName(ProviderState state)
{
    switch (state) {
    case ProviderState::Searching:
        return QStringLiteral("searching");
    case ProviderState::Done:
        return QStringLiteral("done");
    case ProviderState::Failed:
        return QStringLiteral("failed");
    case ProviderState::Timeout:
        return QStringLiteral("timeout");
    case ProviderState::Cancelled:
        return QStringLiteral("cancelled");
    }
    return {};
}

} // namespace

SubtitlesVm::SubtitlesVm(SubtitleService *service, QObject *parent)
    : QObject(parent)
    , m_service(service)
{
    connect(service, &SubtitleService::changed, this, &SubtitlesVm::changed);
}

bool SubtitlesVm::available() const
{
    return m_service->isAvailable();
}

QString SubtitlesVm::phase() const
{
    switch (m_service->phase()) {
    case SubtitleService::Phase::Idle:
        return QStringLiteral("idle");
    case SubtitleService::Phase::Searching:
        return QStringLiteral("searching");
    case SubtitleService::Phase::Finished:
        return QStringLiteral("finished");
    case SubtitleService::Phase::Failed:
        return QStringLiteral("failed");
    }
    return {};
}

QString SubtitlesVm::error() const
{
    return m_service->error();
}

QVariantList SubtitlesVm::providers() const
{
    QVariantList out;
    for (const ProviderStatus &p : m_service->providers())
        out.append(QVariantMap{{QStringLiteral("name"), providerName(p.provider)},
                               {QStringLiteral("state"), stateName(p.state)},
                               {QStringLiteral("count"), p.count},
                               {QStringLiteral("error"), p.error}});
    return out;
}

QVariantList SubtitlesVm::results() const
{
    QVariantList out;
    const QString busy = m_service->busyResultId();
    const QString loaded = m_service->loadedResultId();
    for (const SubtitleResult &r : m_service->results())
        out.append(QVariantMap{{QStringLiteral("id"), r.id},
                               {QStringLiteral("provider"), providerName(r.provider)},
                               {QStringLiteral("name"), r.name},
                               {QStringLiteral("language"), languageText(r.language)},
                               {QStringLiteral("matchedBy"), r.matchedBy},
                               {QStringLiteral("score"), r.score},
                               {QStringLiteral("hearingImpaired"), r.hearingImpaired},
                               {QStringLiteral("busy"), r.id == busy},
                               {QStringLiteral("loaded"), r.id == loaded}});
    return out;
}

bool SubtitlesVm::busy() const
{
    return !m_service->busyResultId().isEmpty();
}

bool SubtitlesVm::canSync() const
{
    return m_service->canSyncLoaded();
}

bool SubtitlesVm::syncing() const
{
    return m_service->syncing();
}

QString SubtitlesVm::languagesText() const
{
    QStringList names;
    for (const QString &code : m_service->searchLanguages()) {
        const auto &all = SettingsSchema::subtitleLanguages();
        const auto it = std::ranges::find(all, code, &std::pair<QString, QString>::first);
        names << (it != all.end() ? it->second : code);
    }
    if (names.size() <= 1)
        return names.value(0);
    const QString last = names.takeLast();
    return tr("%1 or %2").arg(names.join(QStringLiteral(", ")), last);
}

} // namespace ol
