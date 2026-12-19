// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "media.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>

namespace ol {

namespace {

QLocale::Language languageOf(const Track &track)
{
    if (track.language.isEmpty())
        return QLocale::AnyLanguage;
    return QLocale::codeToLanguage(track.language);
}

// Qt has no language names in the UI language, so the common ones are
// translatable here (context "Languages"); the rest stay in English.
const char *const kLanguageNames[] = {
    QT_TRANSLATE_NOOP("Languages", "Arabic"),     QT_TRANSLATE_NOOP("Languages", "Basque"),
    QT_TRANSLATE_NOOP("Languages", "Catalan"),    QT_TRANSLATE_NOOP("Languages", "Chinese"),
    QT_TRANSLATE_NOOP("Languages", "Czech"),      QT_TRANSLATE_NOOP("Languages", "Danish"),
    QT_TRANSLATE_NOOP("Languages", "Dutch"),      QT_TRANSLATE_NOOP("Languages", "English"),
    QT_TRANSLATE_NOOP("Languages", "Finnish"),    QT_TRANSLATE_NOOP("Languages", "French"),
    QT_TRANSLATE_NOOP("Languages", "Galician"),   QT_TRANSLATE_NOOP("Languages", "German"),
    QT_TRANSLATE_NOOP("Languages", "Greek"),      QT_TRANSLATE_NOOP("Languages", "Hebrew"),
    QT_TRANSLATE_NOOP("Languages", "Hindi"),      QT_TRANSLATE_NOOP("Languages", "Hungarian"),
    QT_TRANSLATE_NOOP("Languages", "Indonesian"), QT_TRANSLATE_NOOP("Languages", "Italian"),
    QT_TRANSLATE_NOOP("Languages", "Japanese"),   QT_TRANSLATE_NOOP("Languages", "Korean"),
    QT_TRANSLATE_NOOP("Languages", "Polish"),     QT_TRANSLATE_NOOP("Languages", "Portuguese"),
    QT_TRANSLATE_NOOP("Languages", "Romanian"),   QT_TRANSLATE_NOOP("Languages", "Russian"),
    QT_TRANSLATE_NOOP("Languages", "Spanish"),    QT_TRANSLATE_NOOP("Languages", "Swedish"),
    QT_TRANSLATE_NOOP("Languages", "Thai"),       QT_TRANSLATE_NOOP("Languages", "Turkish"),
    QT_TRANSLATE_NOOP("Languages", "Ukrainian"),  QT_TRANSLATE_NOOP("Languages", "Vietnamese"),
};

QString languageName(QLocale::Language language)
{
    const QString english = QLocale::languageToString(language);
    for (const char *name : kLanguageNames)
        if (english == QLatin1String(name))
            return QCoreApplication::translate("Languages", name);
    return english;
}

} // namespace

bool MediaSource::isSubtitleFile() const
{
    static const QStringList kSuffixes{QStringLiteral("srt"), QStringLiteral("ass"), QStringLiteral("ssa"),
                                       QStringLiteral("vtt"), QStringLiteral("sub"), QStringLiteral("sup")};
    const QString name = fileName();
    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    return dot > 0 && kSuffixes.contains(name.mid(dot + 1).toLower());
}

TrackList tracksOfType(const TrackList &tracks, TrackType type)
{
    TrackList out;
    for (const Track &t : tracks)
        if (t.type == type)
            out.append(t);
    std::ranges::sort(out, {}, &Track::id);
    return out;
}

namespace {

// "…[T4TSA.cc].spa-MX.synced.srt" → "Spanish (México) · synced": what a
// subtitle file is, from the end of its name (the engine and most sites name
// them so). Empty when nothing there says.
QString subtitleFileLabel(const QString &path)
{
    static const QRegularExpression language(QStringLiteral("^([a-zA-Z]{2,3})(?:[-_]([a-zA-Z]{2}))?$"));
    QStringList parts = QFileInfo(path).fileName().split(QLatin1Char('.'));
    if (parts.size() < 2)
        return {};
    parts.removeLast(); // the extension
    QStringList tags;
    QString name;
    // From the end: tags, then the language; the rest is the video's name.
    for (int i = int(parts.size()) - 1; i > 0 && name.isEmpty(); --i) {
        const QString token = parts.at(i).toLower();
        if (token == QLatin1String("synced"))
            tags.prepend(QCoreApplication::translate("Languages", "synced"));
        else if (token == QLatin1String("forced"))
            tags.prepend(QCoreApplication::translate("Languages", "forced"));
        else if (token == QLatin1String("sdh") || token == QLatin1String("hi") || token == QLatin1String("cc"))
            tags.prepend(QCoreApplication::translate("Languages", "for the deaf"));
        else if (const auto m = language.match(parts.at(i)); m.hasMatch()) {
            const QLocale::Language lang = QLocale::codeToLanguage(m.captured(1).toLower());
            if (lang == QLocale::AnyLanguage || lang == QLocale::C)
                break;
            name = languageName(lang);
            if (const QLocale::Territory where = QLocale::codeToTerritory(m.captured(2).toUpper());
                !m.captured(2).isEmpty() && where != QLocale::AnyTerritory)
                name += QStringLiteral(" (%1)").arg(QLocale(lang, where).nativeTerritoryName());
        } else {
            break;
        }
    }
    if (name.isEmpty() && tags.isEmpty())
        return {};
    return (QStringList{name} + tags).filter(QRegularExpression(QStringLiteral("."))).join(QStringLiteral(" · "));
}

} // namespace

QString trackLabel(const Track &track)
{
    if (track.external && !track.externalFile.isEmpty()) {
        const QString fromName = subtitleFileLabel(track.externalFile);
        if (!fromName.isEmpty())
            return fromName;
    }

    // The language first: titles are often the same long text on every
    // track ("Downloaded from…"), and get cut short in menus.
    QStringList parts;
    const QLocale::Language language = languageOf(track);
    if (language != QLocale::AnyLanguage)
        parts << languageName(language);
    else if (!track.language.isEmpty())
        parts << track.language;
    if (!track.title.isEmpty() && !parts.contains(track.title, Qt::CaseInsensitive))
        parts << track.title;
    if (parts.isEmpty())
        parts << QStringLiteral("#%1").arg(track.id);
    return parts.join(QStringLiteral(" · "));
}

QString trackShortName(const Track &track)
{
    const QLocale::Language language = languageOf(track);
    if (language == QLocale::AnyLanguage)
        return {};
    QString code = QLocale::languageToCode(language, QLocale::ISO639Part1);
    if (code.isEmpty())
        code = track.language.left(3);
    return code.toUpper();
}

} // namespace ol
