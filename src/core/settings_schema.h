// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "result.h"

#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <optional>

namespace ol {

// Keys of the standard schema.
namespace settings {
inline const QString kVolume = QStringLiteral("audio.volume");
inline const QString kHwdec = QStringLiteral("video.hwdec");
inline const QString kSubtitleLanguage = QStringLiteral("subtitles.language");
inline const QString kSubtitleSecondLanguage = QStringLiteral("subtitles.secondLanguage");
inline const QString kExcludedProviders = QStringLiteral("subtitles.excludedProviders");
inline const QString kThumbnails = QStringLiteral("playback.thumbnails");
inline const QString kResume = QStringLiteral("playback.resume");
inline const QString kUiLanguage = QStringLiteral("ui.language");
inline const QString kTheme = QStringLiteral("appearance.theme");
inline const QString kAccent = QStringLiteral("appearance.accent");
inline const QString kTint = QStringLiteral("appearance.tint");
inline const QString kPanelOpacity = QStringLiteral("appearance.panelOpacity");
inline const QString kPanelBlur = QStringLiteral("appearance.panelBlur");
inline const QString kReopenLast = QStringLiteral("playback.reopenLast");
inline const QString kStayOnTop = QStringLiteral("interface.stayOnTop");
inline const QString kWindowFrame = QStringLiteral("interface.windowFrame");
inline const QString kSingleWindow = QStringLiteral("interface.singleWindow");
inline const QString kSubtitleSize = QStringLiteral("subtitleStyle.size");
inline const QString kSubtitleFont = QStringLiteral("subtitleStyle.font");
inline const QString kSubtitleBold = QStringLiteral("subtitleStyle.bold");
inline const QString kSubtitleColor = QStringLiteral("subtitleStyle.color");
inline const QString kSubtitleBorder = QStringLiteral("subtitleStyle.border");
inline const QString kSubtitleBorderColor = QStringLiteral("subtitleStyle.borderColor");
inline const QString kSubtitleShadow = QStringLiteral("subtitleStyle.shadow");
inline const QString kSubtitleBackground = QStringLiteral("subtitleStyle.background");
inline const QString kSubtitleRaise = QStringLiteral("subtitleStyle.raise");
inline const QString kSubtitleOverrideAss = QStringLiteral("subtitleStyle.overrideAss");
inline const QString kKeyboardPreset = QStringLiteral("keyboard.preset");
inline const QString kKeyboardBindings = QStringLiteral("keyboard.bindings");
inline const QString kCheckUpdates = QStringLiteral("updates.check");
inline const QString kExperimentalUpdates = QStringLiteral("updates.experimental");
inline const QString kLastUpdateCheck = QStringLiteral("updates.lastCheck");
inline const QString kSkippedUpdate = QStringLiteral("updates.skipped");
} // namespace settings

// One preference, declared once: type, default, limits, and everything the
// generated Options dialog shows and searches. Texts are English sources,
// translated on display (context "SettingsSchema").
struct SettingDef
{
    QString key;
    QMetaType type;
    QVariant defaultValue;
    QVariant minimum;          // numbers only; invalid = no limit
    QVariant maximum;
    QStringList choices;       // strings only; empty = free text
    QString category;          // id from SettingsSchema::categories()
    QString title;
    QString description;
    QString keywords;          // comma separated, translatable: what people may search for
    QStringList choiceTitles;  // one per choice
    bool hidden = false;       // kept by the app itself, not shown in Options
    // Hidden, but a choice of the user's that "restore defaults" undoes too
    // (shortcut changes). Other hidden ones (volume…) are left alone.
    bool resettable = false;
    bool restartRequired = false;
    // How Options shows it, when not the plain control of its type:
    // "color" (choices are #rrggbb swatches), "font" (the system's fonts).
    QString widget;
    // "color" only: any #rrggbb is valid too, not just the choices (the
    // user picks their own).
    bool anyColor = false;
    QVariant step;  // numbers: slider step
    QString unit;   // numbers: shown after the value ("%")

    QString displayTitle() const;
};

struct SettingCategory
{
    QString id;
    QString title; // English source
};

class SettingsSchema
{
public:
    // Bumped when stored keys change meaning; SettingsStore migrates.
    // 2: "subtitles.preferredLanguages" (free text) became two lists.
    static constexpr int kVersion = 2;

    // Languages offered for subtitles: ISO 639-3 code and native name.
    static const QList<std::pair<QString, QString>> &subtitleLanguages();

    static const SettingsSchema &standard();
    // Display order of the Options dialog.
    static const QList<SettingCategory> &categories();
    // Translated text of a schema string (titles, descriptions, keywords…).
    static QString tr(const QString &source);

    explicit SettingsSchema(QList<SettingDef> defs);

    const QList<SettingDef> &all() const { return m_defs; }
    std::optional<SettingDef> find(const QString &key) const;

    // Converts to the declared type and checks limits. Numbers out of range
    // and unknown choices are rejected, never clamped silently.
    Result<QVariant> validate(const QString &key, const QVariant &value) const;

private:
    QList<SettingDef> m_defs;
};

} // namespace ol
