// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "updates_vm.h"

#include "update_checker.h"

namespace ol {

UpdatesVm::UpdatesVm(const UpdateChecker *checker, QObject *parent)
    : QObject(parent)
    , m_checker(checker)
{
    connect(checker, &UpdateChecker::changed, this, &UpdatesVm::changed);
}

QString UpdatesVm::version() const
{
    return m_checker->availableVersion();
}

QString UpdatesVm::currentVersion() const
{
    return m_checker->currentVersion();
}

bool UpdatesVm::channelFixed() const
{
    return m_checker->channelFixed();
}

bool UpdatesVm::experimental() const
{
    return m_checker->experimental();
}

QString UpdatesVm::experimentalCommand() const
{
    return m_checker->experimentalInstallCommand();
}

QString UpdatesVm::experimentalInstall() const
{
    switch (m_checker->experimentalStep()) {
    case UpdateChecker::ExperimentalStep::Opening:
        return QStringLiteral("opening");
    case UpdateChecker::ExperimentalStep::Opened:
        return QStringLiteral("opened");
    case UpdateChecker::ExperimentalStep::Failed:
        return QStringLiteral("failed");
    case UpdateChecker::ExperimentalStep::None:
        break;
    }
    return {};
}

bool UpdatesVm::checking() const
{
    return m_checker->checking();
}

bool UpdatesVm::checkFailed() const
{
    return m_checker->checkFailed();
}

QDateTime UpdatesVm::lastChecked() const
{
    return m_checker->lastChecked().toLocalTime();
}

bool UpdatesVm::promptVisible() const
{
    return m_checker->promptVisible();
}

bool UpdatesVm::installable() const
{
    return m_checker->canInstall();
}

bool UpdatesVm::downloading() const
{
    return m_checker->installStep() == UpdateChecker::InstallStep::Downloading;
}

double UpdatesVm::progress() const
{
    return m_checker->installProgress();
}

bool UpdatesVm::failed() const
{
    return m_checker->installStep() == UpdateChecker::InstallStep::Failed;
}

bool UpdatesVm::waiting() const
{
    return m_checker->installStep() == UpdateChecker::InstallStep::Waiting;
}

} // namespace ol
