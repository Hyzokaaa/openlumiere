// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings_vm.h"

#include "settings_schema.h"
#include "settings_store.h"

#include <QDir>
#include <QTranslator>

#include <algorithm>
#include <memory>
#include <vector>

namespace ol {

namespace {

const char *const kContext = "SettingsSchema";

QString kindOf(const SettingDef &def)
{
    if (def.type == QMetaType::fromType<bool>())
        return QStringLiteral("bool");
    if (!def.choices.isEmpty())
        return QStringLiteral("choice");
    if (def.type == QMetaType::fromType<QString>())
        return QStringLiteral("text");
    return QStringLiteral("number");
}

QString categoryTitle(const QString &id)
{
    for (const SettingCategory &c : SettingsSchema::categories())
        if (c.id == id)
            return SettingsSchema::tr(c.title);
    return id;
}

} // namespace

SettingsVm::SettingsVm(SettingsStore *store, const SettingsSchema &schema, const QString &languageDir, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_schema(schema)
{
    connect(store, &SettingsStore::changed, this, [this] {
        ++m_revision;
        Q_EMIT changed();
    });

    // Every translation the app ships, so a search in any language works
    // whatever language the interface is in.
    std::vector<std::unique_ptr<QTranslator>> translators;
    const QStringList files = QDir(languageDir).entryList({QStringLiteral("*.qm")}, QDir::Files);
    for (const QString &file : files) {
        auto t = std::make_unique<QTranslator>();
        if (t->load(file, languageDir))
            translators.push_back(std::move(t));
    }
    const auto everyLanguage = [&](const QString &source) {
        if (source.isEmpty())
            return QString();
        QStringList out{source};
        for (const auto &t : translators)
            if (const QString text = t->translate(kContext, source.toUtf8().constData()); !text.isEmpty())
                out << text;
        return out.join(QLatin1Char(' '));
    };

    for (const SettingDef &def : schema.all()) {
        if (def.hidden)
            continue;
        QStringList parts{everyLanguage(def.title), everyLanguage(def.description), everyLanguage(def.keywords)};
        for (const SettingCategory &c : SettingsSchema::categories())
            if (c.id == def.category)
                parts << everyLanguage(c.title);
        for (const QString &choice : def.choiceTitles)
            parts << everyLanguage(choice);
        m_searchText.insert(def.key, fold(parts.join(QLatin1Char(' '))));
    }
}

QString SettingsVm::fold(const QString &text)
{
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    QString out;
    out.reserve(decomposed.size());
    for (const QChar c : decomposed)
        if (c.category() != QChar::Mark_NonSpacing)
            out.append(c.toCaseFolded());
    return out;
}

QVariantList SettingsVm::categories() const
{
    QVariantList out;
    for (const SettingCategory &c : SettingsSchema::categories()) {
        const bool used = std::ranges::any_of(m_schema.all(), [&](const SettingDef &d) {
            return !d.hidden && d.category == c.id;
        });
        if (used)
            out.append(QVariantMap{{QStringLiteral("id"), c.id}, {QStringLiteral("title"), SettingsSchema::tr(c.title)}});
    }
    return out;
}

QVariantList SettingsVm::settings(const QString &query, const QString &category) const
{
    const QStringList words = fold(query).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    QVariantList out;
    // Category order first, then declaration order inside each.
    for (const SettingCategory &c : SettingsSchema::categories()) {
        if (words.isEmpty() && !category.isEmpty() && c.id != category)
            continue;
        for (const SettingDef &def : m_schema.all()) {
            if (def.hidden || def.category != c.id)
                continue;
            const QString haystack = m_searchText.value(def.key);
            if (!std::ranges::all_of(words, [&](const QString &w) { return haystack.contains(w); }))
                continue;
            out.append(describe(def.key));
        }
    }
    return out;
}

bool SettingsVm::customized(const QString &category) const
{
    return m_store->isCustomized(category);
}

QVariant SettingsVm::value(const QString &key) const
{
    return m_store->value(key);
}

QVariantMap SettingsVm::describe(const QString &key) const
{
    const SettingDef def = *m_schema.find(key);
    QVariantList choices;
    for (qsizetype i = 0; i < def.choices.size(); ++i)
        choices.append(QVariantMap{
            {QStringLiteral("value"), def.choices.at(i)},
            {QStringLiteral("title"), SettingsSchema::tr(def.choiceTitles.value(i, def.choices.at(i)))},
        });
    return {
        {QStringLiteral("key"), def.key},
        {QStringLiteral("title"), def.displayTitle()},
        {QStringLiteral("description"), SettingsSchema::tr(def.description)},
        {QStringLiteral("category"), def.category},
        {QStringLiteral("categoryTitle"), categoryTitle(def.category)},
        {QStringLiteral("kind"), kindOf(def)},
        {QStringLiteral("value"), m_store->value(def.key)},
        {QStringLiteral("choices"), choices},
        {QStringLiteral("restartRequired"), def.restartRequired},
        {QStringLiteral("widget"), def.widget},
        {QStringLiteral("anyColor"), def.anyColor},
        {QStringLiteral("minimum"), def.minimum},
        {QStringLiteral("maximum"), def.maximum},
        {QStringLiteral("step"), def.step},
        {QStringLiteral("unit"), def.unit},
    };
}

} // namespace ol
