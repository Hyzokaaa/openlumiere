// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings_store.h"

#include "osd.h"

#include "action_registry.h"
#include "languages.h"

#include <QJsonDocument>

#include <algorithm>
#include <QLoggingCategory>
#include <QCoreApplication>
#include <QJsonObject>

namespace ol {

namespace {

const QString kVersionKey = QStringLiteral("schemaVersion");
const QString kValuesKey = QStringLiteral("settings");

} // namespace

SettingsStore::SettingsStore(const SettingsSchema &schema, QObject *parent)
    : QObject(parent)
    , m_schema(schema)
{
    for (const SettingDef &def : m_schema.all())
        m_values.insert(def.key, def.defaultValue);
}

QVariant SettingsStore::value(const QString &key) const
{
    return m_values.value(key);
}

Result<void> SettingsStore::set(const QString &key, const QVariant &value)
{
    auto checked = m_schema.validate(key, value);
    if (!checked)
        return std::unexpected(checked.error());
    m_kept.remove(key); // the user's choice now
    if (m_values.value(key) == *checked)
        return {};
    m_values.insert(key, *checked);
    Q_EMIT changed(key, *checked);
    return {};
}

// 1 → 2: the free-text list ("es, en") becomes the first and second
// language, kept when they are among the offered ones.
void SettingsStore::migrateSubtitleLanguages(QJsonObject &stored)
{
    const QString oldKey = QStringLiteral("subtitles.preferredLanguages");
    const QStringList codes = stored.take(oldKey).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    QStringList kept;
    for (const QString &code : codes) {
        const QString c = languageCode3(code);
        const bool offered = std::ranges::any_of(SettingsSchema::subtitleLanguages(),
                                                 [&](const auto &language) { return language.first == c; });
        if (offered && !kept.contains(c))
            kept << c;
    }
    if (kept.size() > 0)
        stored.insert(settings::kSubtitleLanguage, kept[0]);
    if (kept.size() > 1)
        stored.insert(settings::kSubtitleSecondLanguage, kept[1]);
}

Result<QStringList> SettingsStore::loadJson(const QByteArray &json)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (!doc.isObject())
        return fail(Error::Code::InvalidArgument, QStringLiteral("settings.json: %1").arg(parseError.errorString()));

    const QJsonObject root = doc.object();
    const int version = root.value(kVersionKey).toInt(0);
    if (version > SettingsSchema::kVersion)
        return fail(Error::Code::Unsupported,
                    QStringLiteral("settings.json is from a newer version (%1 > %2)")
                        .arg(version)
                        .arg(SettingsSchema::kVersion));
    // Migrations from older versions go here, oldest first.
    QJsonObject stored = root.value(kValuesKey).toObject();
    if (version < 2)
        migrateSubtitleLanguages(stored);

    QStringList warnings;
    for (auto it = stored.begin(); it != stored.end(); ++it) {
        if (!m_schema.find(it.key())) {
            warnings << QStringLiteral("unknown setting %1 kept for the version that knows it").arg(it.key());
            m_kept.insert(it.key(), it.value());
            continue;
        }
        if (auto r = set(it.key(), it.value().toVariant()); !r) {
            warnings << r.error().message + QStringLiteral(" (default used, the value kept)");
            m_kept.insert(it.key(), it.value());
        }
    }
    return warnings;
}

QString SettingsStore::choiceText(const QString &key) const
{
    const auto def = m_schema.find(key);
    if (!def)
        return {};
    const auto at = def->choices.indexOf(m_values.value(key).toString());
    const auto tr = [](const QString &source) {
        return QCoreApplication::translate("SettingsSchema", source.toUtf8().constData());
    };
    const QString choice = at >= 0 && at < def->choiceTitles.size() ? tr(def->choiceTitles.at(at)) : m_values.value(key).toString();
    return tr(def->title) + QStringLiteral(": ") + choice;
}

Result<void> SettingsStore::cycle(const QString &key)
{
    const auto def = m_schema.find(key);
    if (!def || def->choices.isEmpty())
        return fail(Error::Code::InvalidArgument, QStringLiteral("%1 has no choices").arg(key));
    const auto at = def->choices.indexOf(m_values.value(key).toString());
    return set(key, def->choices.at((at + 1) % def->choices.size()));
}

namespace {

bool restorable(const SettingDef &def, const QString &category)
{
    return (!def.hidden || def.resettable) && (category.isEmpty() || def.category == category);
}

} // namespace

void SettingsStore::restoreDefaults(const QString &category)
{
    for (const SettingDef &def : m_schema.all())
        if (restorable(def, category))
            (void)set(def.key, def.defaultValue);
}

bool SettingsStore::isCustomized(const QString &category) const
{
    for (const SettingDef &def : m_schema.all())
        if (restorable(def, category) && m_values.value(def.key) != def.defaultValue)
            return true;
    return false;
}

Result<void> SettingsStore::registerInto(ActionRegistry &registry, Osd *osd)
{
    if (auto r = registry.add({QStringLiteral("settings.restoreDefaults"), QStringLiteral(QT_TR_NOOP("Restore defaults")),
                               [this, osd](const QVariant &arg) {
                                   restoreDefaults(arg.toString());
                                   if (osd)
                                       osd->show(tr("Defaults restored"));
                               },
                               {}, staticMetaObject.className()});
        !r)
        return r;
    if (auto r = registry.add({QStringLiteral("settings.set"), QStringLiteral(QT_TR_NOOP("Change a setting")),
                               [this](const QVariant &arg) {
                                   const QVariantMap m = arg.toMap();
                                   if (auto r = set(m.value(QStringLiteral("key")).toString(),
                                                    m.value(QStringLiteral("value")));
                                       !r)
                                       qWarning().noquote() << "settings.set:" << r.error().message;
                               },
                               {}, staticMetaObject.className()});
        !r)
        return r;
    return registry.add({QStringLiteral("settings.cycle"), QStringLiteral(QT_TR_NOOP("Next choice of a setting")),
                         [this, osd](const QVariant &arg) {
                             const QString key = arg.toString();
                             if (auto r = cycle(key); !r) {
                                 qWarning().noquote() << "settings.cycle:" << r.error().message;
                                 return;
                             }
                             if (osd)
                                 osd->show(choiceText(key));
                         },
                         {}, staticMetaObject.className()});
}

QByteArray SettingsStore::toJson() const
{
    QJsonObject values = m_kept;
    for (const SettingDef &def : m_schema.all())
        if (!m_kept.contains(def.key))
            values.insert(def.key, QJsonValue::fromVariant(m_values.value(def.key)));
    QJsonObject root;
    root.insert(kVersionKey, SettingsSchema::kVersion);
    root.insert(kValuesKey, values);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

} // namespace ol
