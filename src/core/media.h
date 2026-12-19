// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>
#include <QString>
#include <QUrl>

namespace ol {

// What to play, as the engine understands it: a local path or any URL the
// engine accepts (including non-standard ones like "av://lavfi:..." that
// QUrl cannot represent).
struct MediaSource
{
    QString location;

    static MediaSource fromUrl(const QUrl &url)
    {
        return MediaSource{url.isLocalFile() ? url.toLocalFile() : url.toString()};
    }

    bool isValid() const { return !location.isEmpty(); }
    // By extension: .srt, .ass, .ssa, .vtt, .sub, .sup.
    bool isSubtitleFile() const;
    // Last path component, for titles and messages.
    QString fileName() const { return location.section(QLatin1Char('/'), -1); }
};

enum class TrackType { Video, Audio, Subtitle };

struct Track
{
    TrackType type = TrackType::Video;
    int id = 0; // engine track id, unique per type
    QString title;
    QString language;
    QString codec;
    bool selected = false;
    bool external = false;
    QString externalFile; // path of an external track (a loaded .srt…)

    friend bool operator==(const Track &, const Track &) = default;
};

using TrackList = QList<Track>;

// Tracks of one type, sorted by id.
TrackList tracksOfType(const TrackList &tracks, TrackType type);

// "Japanese", "English · Commentary", "#3": for menus and the OSD.
QString trackLabel(const Track &track);
// Two-letter language code in upper case ("JA"), or empty if unknown.
QString trackShortName(const Track &track);

enum class SeekMode { Relative, Absolute, AbsolutePercent };

} // namespace ol
