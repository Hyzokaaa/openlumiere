// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "media.h"

#include <QCoreApplication>
#include <QLocale>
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

QString trackLabel(const Track &track)
{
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
