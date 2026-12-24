// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings_schema.h"

#include "i_player_backend.h"

#include <QCoreApplication>
#include <QRegularExpression>

#include <algorithm>

namespace ol {

namespace {

// The first entry ("" = same as the interface / none) and then every
// subtitle language.
QStringList languageChoices(const QString &first)
{
    QStringList out{first};
    for (const auto &[code, name] : SettingsSchema::subtitleLanguages())
        out << code;
    return out;
}

QStringList languageTitles(const QString &first)
{
    QStringList out{first};
    for (const auto &[code, name] : SettingsSchema::subtitleLanguages())
        out << name;
    return out;
}

} // namespace

const QList<std::pair<QString, QString>> &SettingsSchema::subtitleLanguages()
{
    // Names stay in their own language, like the interface languages.
    static const QList<std::pair<QString, QString>> list{
        {QStringLiteral("spa"), QStringLiteral("Español")},
        {QStringLiteral("eng"), QStringLiteral("English")},
        {QStringLiteral("por"), QStringLiteral("Português")},
        {QStringLiteral("fra"), QStringLiteral("Français")},
        {QStringLiteral("deu"), QStringLiteral("Deutsch")},
        {QStringLiteral("ita"), QStringLiteral("Italiano")},
        {QStringLiteral("cat"), QStringLiteral("Català")},
        {QStringLiteral("nld"), QStringLiteral("Nederlands")},
        {QStringLiteral("pol"), QStringLiteral("Polski")},
        {QStringLiteral("ron"), QStringLiteral("Română")},
        {QStringLiteral("ces"), QStringLiteral("Čeština")},
        {QStringLiteral("hun"), QStringLiteral("Magyar")},
        {QStringLiteral("swe"), QStringLiteral("Svenska")},
        {QStringLiteral("dan"), QStringLiteral("Dansk")},
        {QStringLiteral("nor"), QStringLiteral("Norsk")},
        {QStringLiteral("fin"), QStringLiteral("Suomi")},
        {QStringLiteral("tur"), QStringLiteral("Türkçe")},
        {QStringLiteral("ell"), QStringLiteral("Ελληνικά")},
        {QStringLiteral("rus"), QStringLiteral("Русский")},
        {QStringLiteral("ukr"), QStringLiteral("Українська")},
        {QStringLiteral("heb"), QStringLiteral("עברית")},
        {QStringLiteral("ara"), QStringLiteral("العربية")},
        {QStringLiteral("hin"), QStringLiteral("हिन्दी")},
        {QStringLiteral("ind"), QStringLiteral("Bahasa Indonesia")},
        {QStringLiteral("vie"), QStringLiteral("Tiếng Việt")},
        {QStringLiteral("tha"), QStringLiteral("ไทย")},
        {QStringLiteral("zho"), QStringLiteral("中文")},
        {QStringLiteral("jpn"), QStringLiteral("日本語")},
        {QStringLiteral("kor"), QStringLiteral("한국어")},
    };
    return list;
}

const SettingsSchema &SettingsSchema::standard()
{
    static const SettingsSchema schema({
        {
            .key = settings::kUiLanguage,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .choices = {QString(), QStringLiteral("en"), QStringLiteral("en_GB"), QStringLiteral("es")},
            .category = QStringLiteral("interface"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Language")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Language of menus, buttons and messages.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "language, translation, interface language, locale")),
            // Language names stay in their own language.
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Same as the system")), QStringLiteral("English (US)"),
                             QStringLiteral("English (UK)"), QStringLiteral("Español")},
        },
        {
            .key = settings::kTheme,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("dark"),
            .choices = {QStringLiteral("dark"), QStringLiteral("black"), QStringLiteral("graphite")},
            .category = QStringLiteral("appearance"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Theme")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Pure black blends the panels with the video in the dark; graphite is lighter, for a lit room.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "theme, dark, black, oled, graphite, grey, look, appearance, skin")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Dark")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Pure black")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Graphite"))},
        },
        {
            .key = settings::kAccent,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("#2dd4bf"),
            .choices = {QStringLiteral("system"), QStringLiteral("#2dd4bf"), QStringLiteral("#4f8ff7"),
                        QStringLiteral("#8b7cf6"), QStringLiteral("#f06aa8"), QStringLiteral("#f2555a"),
                        QStringLiteral("#f59b42"), QStringLiteral("#f5c542"), QStringLiteral("#5ccf6e")},
            .category = QStringLiteral("appearance"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Accent colour")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Buttons, the progress bar and what is selected.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "accent, colour, color, highlight, theme, system colour")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Same as the system")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Turquoise")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Blue")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Violet")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Pink")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Red")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Orange")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Amber")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Green"))},
            .widget = QStringLiteral("color"),
            .anyColor = true,
        },
        {
            .key = settings::kTint,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .choices = {QString(), QStringLiteral("#3f6fd8"), QStringLiteral("#2fa58a"),
                        QStringLiteral("#d8943f"), QStringLiteral("#9a5fd8"), QStringLiteral("#d85f86")},
            .category = QStringLiteral("appearance"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Background tint")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "A touch of colour in the panels and menus; they stay dark.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "tint, background, colour, color, hue, warm, cool, theme")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "None")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Blue")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Green")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Warm")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Violet")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Rose"))},
            .widget = QStringLiteral("color"),
            .anyColor = true,
        },
        {
            .key = settings::kPanelOpacity,
            .type = QMetaType::fromType<double>(),
            .defaultValue = 100.0,
            .minimum = 40.0,
            .maximum = 100.0,
            .category = QStringLiteral("appearance"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Panel opacity")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Below 100 %, the controls and the side panel let the colours of the video show through. The picture is never covered, except in fullscreen, where they float over it.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "opacity, transparency, transparent, see-through, glass, panels, control bar, translucent")),
            .step = 5.0,
            .unit = QStringLiteral("%"),
        },
        {
            .key = settings::kPanelBlur,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = true,
            .category = QStringLiteral("appearance"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Blur what is behind the panels")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Like frosted glass: the video shows through, and the text stays easy to read. Only with see-through panels.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "blur, frosted glass, glass, acrylic, transparency, panels")),
        },
        {
            .key = settings::kStayOnTop,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("never"),
            .choices = {QStringLiteral("never"), QStringLiteral("playing"), QStringLiteral("always")},
            .category = QStringLiteral("interface"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Stay on top")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Keep the player above other windows.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "on top, always on top, pin, float, above other windows, topmost")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Normal")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "While playing")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Always"))},
        },
        {
            .key = settings::kWindowFrame,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("app"),
            .choices = {QStringLiteral("app"), QStringLiteral("system")},
            .category = QStringLiteral("interface"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Window title bar")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "OpenLumière's own bar, which hides while you watch, or the one of your desktop.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "title bar, window frame, decorations, borders, minimize, maximize, close")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "OpenLumière")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "System"))},
            .restartRequired = true,
        },
        {
            .key = settings::kSingleWindow,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = false,
            .category = QStringLiteral("interface"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Use a single window")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Videos opened from the file manager or the taskbar play in the window that is already open, instead of a new one.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "single window, one window, single instance, new window, reuse, multiple windows")),
        },
        {
            .key = settings::kThumbnails,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = true,
            .category = QStringLiteral("playback"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Previews on the progress bar")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "A small picture of the moment under the pointer. Turn it off on a slow computer.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "thumbnails, preview, progress bar, seek bar, picture, hover")),
        },
        {
            .key = settings::kResume,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = true,
            .category = QStringLiteral("playback"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Resume where you left off")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Opening a video you started continues from the same point, with the same audio and subtitles.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "resume, continue, remember position, last position, history")),
        },
        {
            .key = settings::kReopenLast,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = true,
            .category = QStringLiteral("playback"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Open the last video on start")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Starting OpenLumière without a file brings back the last video, paused where you left it.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "start, startup, last video, reopen, session, restore")),
        },
        {
            // ISO 639-3. Empty: the interface language.
            .key = settings::kSubtitleLanguage,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .choices = languageChoices(QString()),
            .category = QStringLiteral("subtitles"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Subtitle language")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Used to pick a subtitle track in the file and to search online.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, language, captions, search, preferred")),
            .choiceTitles = languageTitles(QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Same as the interface"))),
        },
        {
            .key = settings::kSubtitleSecondLanguage,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .choices = languageChoices(QString()),
            .category = QStringLiteral("subtitles"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Second subtitle language")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "When there are none in the first one.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, language, captions, fallback, second, alternative")),
            .choiceTitles = languageTitles(QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "None"))),
        },
        {
            .key = settings::kHwdec,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("auto-safe"),
            .choices = {QStringLiteral("auto-safe"), QStringLiteral("auto"), QStringLiteral("no")},
            .category = QStringLiteral("video"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Hardware decoding")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Let the graphics card decode video: smoother and lighter on the battery. Turn it off if the picture looks wrong.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "hardware, gpu, graphics card, acceleration, decoding, performance, battery")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Automatic (safe)")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Automatic (all)")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Off"))},
            .restartRequired = true,
        },
        {
            .key = settings::kSubtitleSize,
            .type = QMetaType::fromType<double>(),
            .defaultValue = 100.0,
            .minimum = 50.0,
            .maximum = 200.0,
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Size")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, size, bigger, smaller, font size, text, read")),
            .step = 5.0,
            .unit = QStringLiteral("%"),
        },
        {
            .key = settings::kSubtitleFont,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Font")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, font, typeface, letters, text")),
            .widget = QStringLiteral("font"),
        },
        {
            .key = settings::kSubtitleBold,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = false,
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Bold")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, bold, thick, heavy, text")),
        },
        {
            .key = settings::kSubtitleColor,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("#ffffff"),
            .choices = {QStringLiteral("#ffffff"), QStringLiteral("#ffe94d"), QStringLiteral("#7fe3ff"),
                        QStringLiteral("#9df27f"), QStringLiteral("#ffb0d9"), QStringLiteral("#d0d0d0")},
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Text colour")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, colour, color, text, yellow, white")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "White")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Yellow")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Light blue")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Light green")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Pink")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Grey"))},
            .widget = QStringLiteral("color"),
        },
        {
            .key = settings::kSubtitleBorder,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("normal"),
            .choices = {QStringLiteral("none"), QStringLiteral("thin"), QStringLiteral("normal"), QStringLiteral("thick")},
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Outline")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "A border around the letters, to read them over any picture.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, outline, border, edge, contrast")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "None")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Thin")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Normal")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Thick"))},
        },
        {
            .key = settings::kSubtitleBorderColor,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("#000000"),
            .choices = {QStringLiteral("#000000"), QStringLiteral("#3a3a3a"), QStringLiteral("#1b2a4a"), QStringLiteral("#ffffff")},
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Outline colour")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, outline, border, colour, color")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Black")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Dark grey")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Navy")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "White"))},
            .widget = QStringLiteral("color"),
        },
        {
            .key = settings::kSubtitleShadow,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = false,
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Shadow")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, shadow, drop shadow, depth")),
        },
        {
            .key = settings::kSubtitleBackground,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("none"),
            .choices = {QStringLiteral("none"), QStringLiteral("translucent"), QStringLiteral("solid")},
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Background")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "A box behind the text, for bright scenes.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, background, box, behind, dark, contrast, bright")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "None")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Translucent")), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Solid"))},
        },
        {
            .key = settings::kSubtitleRaise,
            .type = QMetaType::fromType<double>(),
            .defaultValue = 0.0,
            .minimum = 0.0,
            .maximum = 40.0,
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Height")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "How far above the bottom of the picture. Where the video has black bars, subtitles use them.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, position, height, raise, higher, lower, bottom, black bars")),
            .step = 1.0,
            .unit = QStringLiteral("%"),
        },
        {
            .key = settings::kSubtitleOverrideAss,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = false,
            .category = QStringLiteral("subtitleStyle"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Also for subtitles with their own style")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "ASS subtitles (common in anime) bring their own fonts, colours and signs. On: they look like the others, but signs and karaoke may break.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "subtitles, ass, ssa, anime, style, override, force, karaoke")),
        },
        {
            .key = settings::kKeyboardPreset,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QStringLiteral("openlumiere"),
            .choices = {QStringLiteral("openlumiere"), QStringLiteral("mpv"), QStringLiteral("vlc"), QStringLiteral("potplayer")},
            .category = QStringLiteral("keyboard"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Shortcuts")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Start from OpenLumière's keys or from those of another player. Your changes stay on top of it.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "keyboard, shortcuts, keys, hotkeys, mouse, wheel, preset, mpv, vlc, potplayer")),
            .choiceTitles = {QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "OpenLumière")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Like mpv")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Like VLC")),
                             QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Like PotPlayer"))},
        },
        {
            // The user's changes to the preset (KeymapService).
            .key = settings::kKeyboardBindings,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .category = QStringLiteral("keyboard"),
            .title = QStringLiteral("Shortcut changes"),
            .hidden = true,
            .resettable = true,
        },
        {
            .key = settings::kCheckUpdates,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = true,
            .category = QStringLiteral("updates"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Tell me about new versions")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Once a day OpenLumière looks at the list of published versions and tells you when there is a newer one. Nothing about you is sent, and nothing is installed without you.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "update, updates, new version, upgrade, check, release, download")),
        },
        {
            .key = settings::kExperimentalUpdates,
            .type = QMetaType::fromType<bool>(),
            .defaultValue = false,
            .category = QStringLiteral("updates"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Experimental versions")),
            .description = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Also get test builds of what comes next, made every time something changes. They may have bugs.")),
            .keywords = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "experimental, beta, test, nightly, development, preview, channel, update")),
        },
        {
            // When the list of versions was last read (UTC, ISO 8601).
            .key = settings::kLastUpdateCheck,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .category = QStringLiteral("updates"),
            .title = QStringLiteral("Last check"),
            .hidden = true,
        },
        {
            // Subtitle sites left out of searches (tapped off in the panel),
            // comma separated engine ids.
            .key = settings::kExcludedProviders,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .category = QStringLiteral("subtitles"),
            .title = QStringLiteral("Sites left out"),
            .hidden = true,
            .resettable = true,
        },
        {
            // A version the user chose not to hear about again.
            .key = settings::kSkippedUpdate,
            .type = QMetaType::fromType<QString>(),
            .defaultValue = QString(),
            .category = QStringLiteral("updates"),
            .title = QStringLiteral("Skipped version"),
            .hidden = true,
        },
        {
            .key = settings::kVolume,
            .type = QMetaType::fromType<double>(),
            .defaultValue = 100.0,
            .minimum = 0.0,
            .maximum = IPlayerBackend::kMaxVolume,
            .category = QStringLiteral("audio"),
            .title = QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Volume")),
            .hidden = true, // remembered from the player
        },
    });
    return schema;
}

const QList<SettingCategory> &SettingsSchema::categories()
{
    static const QList<SettingCategory> list{
        {QStringLiteral("interface"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Interface"))},
        {QStringLiteral("appearance"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Appearance"))},
        {QStringLiteral("playback"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Playback"))},
        {QStringLiteral("subtitles"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Subtitles"))},
        {QStringLiteral("subtitleStyle"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Subtitle style"))},
        {QStringLiteral("video"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Video"))},
        {QStringLiteral("audio"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Audio"))},
        {QStringLiteral("keyboard"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Keyboard and mouse"))},
        {QStringLiteral("updates"), QStringLiteral(QT_TRANSLATE_NOOP("SettingsSchema", "Updates"))},
    };
    return list;
}

QString SettingsSchema::tr(const QString &source)
{
    return source.isEmpty() ? source : QCoreApplication::translate("SettingsSchema", source.toUtf8().constData());
}

QString SettingDef::displayTitle() const
{
    return SettingsSchema::tr(title);
}

SettingsSchema::SettingsSchema(QList<SettingDef> defs)
    : m_defs(std::move(defs))
{
}

std::optional<SettingDef> SettingsSchema::find(const QString &key) const
{
    const auto it = std::ranges::find(m_defs, key, &SettingDef::key);
    if (it == m_defs.end())
        return std::nullopt;
    return *it;
}

Result<QVariant> SettingsSchema::validate(const QString &key, const QVariant &value) const
{
    const auto def = find(key);
    if (!def)
        return fail(Error::Code::NotFound, QStringLiteral("unknown setting %1").arg(key));

    // JSON has one number type and no strict booleans: accept only the
    // conversions that cannot lose meaning.
    const QMetaType from = value.metaType();
    const bool isNumber = from == QMetaType::fromType<double>() || from == QMetaType::fromType<int>()
                          || from == QMetaType::fromType<qlonglong>();
    QVariant converted;
    if (def->type == QMetaType::fromType<double>() && isNumber)
        converted = value.toDouble();
    else if (def->type == QMetaType::fromType<bool>() && from == QMetaType::fromType<bool>())
        converted = value.toBool();
    else if (def->type == QMetaType::fromType<QString>() && from == QMetaType::fromType<QString>())
        converted = value.toString();
    else
        return fail(Error::Code::InvalidArgument, QStringLiteral("%1: expected %2").arg(key, def->type.name()));

    if (def->minimum.isValid() && converted.toDouble() < def->minimum.toDouble())
        return fail(Error::Code::InvalidArgument, QStringLiteral("%1: below %2").arg(key, def->minimum.toString()));
    if (def->maximum.isValid() && converted.toDouble() > def->maximum.toDouble())
        return fail(Error::Code::InvalidArgument, QStringLiteral("%1: above %2").arg(key, def->maximum.toString()));
    static const QRegularExpression hexColor(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    if (def->anyColor && hexColor.match(converted.toString()).hasMatch())
        return QVariant(converted.toString().toLower());
    if (!def->choices.isEmpty() && !def->choices.contains(converted.toString()))
        return fail(Error::Code::InvalidArgument,
                    QStringLiteral("%1: must be one of %2").arg(key, def->choices.join(QLatin1String(", "))));
    return converted;
}

} // namespace ol
