// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "result.h"
#include "settings_schema.h"

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

namespace ol {

// Current preference values, always valid against the schema. Knows the
// settings.json format but not where the file lives (see SettingsFile).
class ActionRegistry;
class Osd;

class SettingsStore final : public QObject
{
    Q_OBJECT

public:
    explicit SettingsStore(const SettingsSchema &schema = SettingsSchema::standard(), QObject *parent = nullptr);

    QVariant value(const QString &key) const;
    double doubleValue(const QString &key) const { return value(key).toDouble(); }
    bool boolValue(const QString &key) const { return value(key).toBool(); }
    QString stringValue(const QString &key) const { return value(key).toString(); }

    // Emits changed() only when the stored value actually changes.
    Result<void> set(const QString &key, const QVariant &value);

    // Back to the defaults: the settings Options shows (and the hidden ones
    // marked resettable) of one category, or of all when it is empty.
    void restoreDefaults(const QString &category = {});
    // Some setting restoreDefaults(category) would change.
    bool isCustomized(const QString &category = {}) const;

    // Moves a choice setting to its next choice, after the last back to the
    // first.
    Result<void> cycle(const QString &key);
    // "Stay on top: Always", translated: what a choice setting is now.
    QString choiceText(const QString &key) const;

    // "settings.set" with {key, value}: how the Options dialog changes things.
    // "settings.restoreDefaults" with a category, or nothing for all.
    // "settings.cycle" with the key: buttons that step through the choices;
    // with an osd, the new choice is shown ("Stay on top: Always").
    Result<void> registerInto(ActionRegistry &registry, Osd *osd = nullptr);

    // Reads settings.json. Unknown keys are dropped and invalid values fall
    // back to their default; each problem is returned as a warning. Fails
    // only when the document is not JSON at all or comes from a newer
    // version (then nothing is changed, so a downgrade cannot wipe it).
    Result<QStringList> loadJson(const QByteArray &json);
    QByteArray toJson() const;

Q_SIGNALS:
    void changed(const QString &key, const QVariant &value);

private:
    static void migrateSubtitleLanguages(QJsonObject &stored);

    const SettingsSchema &m_schema;
    QVariantMap m_values; // every schema key, always
    // What the file had that this version cannot use: settings of a newer
    // version, values it does not know. Written back unchanged, so running
    // an older version never loses them (unless the user sets that key).
    QJsonObject m_kept;
};

} // namespace ol
