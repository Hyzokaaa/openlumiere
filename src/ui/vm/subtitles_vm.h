// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

namespace ol {

class SubtitleService;

// Online subtitle search for the side panel. Commands are actions:
// subtitles.search, subtitles.cancelSearch, subtitles.use(resultId),
// subtitles.syncAudio.
class SubtitlesVm : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the application")

    Q_PROPERTY(bool available READ available NOTIFY changed)
    // "idle", "searching", "finished", "failed"
    Q_PROPERTY(QString phase READ phase NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    // [{name, state ("searching", "done", "failed", "timeout", "cancelled"), count, error}]
    Q_PROPERTY(QVariantList providers READ providers NOTIFY changed)
    // [{id, provider, name, language, matchedBy, score, hearingImpaired, busy, loaded}]
    Q_PROPERTY(QVariantList results READ results NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canSync READ canSync NOTIFY changed)
    Q_PROPERTY(bool syncing READ syncing NOTIFY changed)
    // The languages searched, as people say them: "español o inglés".
    Q_PROPERTY(QString languagesText READ languagesText NOTIFY changed)

public:
    explicit SubtitlesVm(SubtitleService *service, QObject *parent = nullptr);

    bool available() const;
    QString phase() const;
    QString error() const;
    QVariantList providers() const;
    QString languagesText() const;
    QVariantList results() const;
    bool busy() const;
    bool canSync() const;
    bool syncing() const;

Q_SIGNALS:
    void changed();

private:
    SubtitleService *m_service;
};

} // namespace ol
