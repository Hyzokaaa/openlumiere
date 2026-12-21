// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

namespace ol {

class UpdateChecker;

// Whether a newer OpenLumière is out, for the prompt and the title bar.
class UpdatesVm : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the application")

    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString version READ version NOTIFY changed)
    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
    Q_PROPERTY(bool checking READ checking NOTIFY changed)
    Q_PROPERTY(bool checkFailed READ checkFailed NOTIFY changed)
    // Local time; invalid when it never looked.
    Q_PROPERTY(QDateTime lastChecked READ lastChecked NOTIFY changed)
    // A Flatpak: the channel is the installed branch, not an option.
    Q_PROPERTY(bool channelFixed READ channelFixed CONSTANT)
    Q_PROPERTY(bool experimental READ experimental NOTIFY changed)
    // "" / "opening" / "opened" / "failed": OpenLumière Experimental handed
    // to the system's installer.
    Q_PROPERTY(QString experimentalInstall READ experimentalInstall NOTIFY changed)
    Q_PROPERTY(QString experimentalCommand READ experimentalCommand CONSTANT)
    Q_PROPERTY(bool promptVisible READ promptVisible NOTIFY changed)
    // It can update itself (Windows setup): "Update now" instead of "Download".
    Q_PROPERTY(bool installable READ installable NOTIFY changed)
    Q_PROPERTY(bool downloading READ downloading NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed) // 0..1
    Q_PROPERTY(bool failed READ failed NOTIFY changed)
    // Out, but not yet installable here: it installs by itself in a while.
    Q_PROPERTY(bool waiting READ waiting NOTIFY changed)

public:
    explicit UpdatesVm(const UpdateChecker *checker, QObject *parent = nullptr);

    bool available() const { return !version().isEmpty(); }
    QString version() const;
    QString currentVersion() const;
    bool checking() const;
    bool channelFixed() const;
    bool experimental() const;
    QString experimentalInstall() const;
    QString experimentalCommand() const;
    bool checkFailed() const;
    QDateTime lastChecked() const;
    bool promptVisible() const;
    bool installable() const;
    bool downloading() const;
    double progress() const;
    bool failed() const;
    bool waiting() const;

Q_SIGNALS:
    void changed();

private:
    const UpdateChecker *m_checker;
};

} // namespace ol
