// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "result.h"

#include <QFuture>
#include <QString>
#include <QUrl>

#include <functional>
#include <optional>

namespace ol {

// Puts a newer version in place of this one, where the app was installed
// in a way that allows it (the Windows installer or portable zip, a Flatpak
// from our repository). Implemented in src/platform; elsewhere it cannot
// install and the user downloads by hand.
class IUpdateInstaller
{
public:
    virtual ~IUpdateInstaller() = default;

    // End of the name of the release file it installs
    // ("-windows-x64-setup.exe", "-windows-x64.zip"); empty when it cannot
    // install here.
    virtual QString packageSuffix() const = 0;

    // It updates from its own source (Flatpak's repository) and needs no
    // release file: install() then gets empty URLs.
    virtual bool updatesFromRepository() const { return false; }

    // Where the installation itself fixes the channel (a Flatpak's branch):
    // true for experimental builds, false for releases. Empty: the user
    // chooses in Options.
    virtual std::optional<bool> fixedExperimental() const { return std::nullopt; }

    // Where the channel is the installation (Flatpak): hands the
    // experimental one to the system's installer, which asks the user.
    virtual QFuture<Result<void>> installExperimental()
    {
        return QtFuture::makeReadyValueFuture(
            Result<void>(fail(Error::Code::Unsupported, QStringLiteral("the channel is an option here"))));
    }

    // The same, for a terminal: works where no software centre takes the
    // file. Empty where the channel is an option.
    virtual QString experimentalInstallCommand() const { return {}; }

    // Downloads the package and the release's SHA256SUMS, checks the
    // package against it (checksumFor) and starts installing. `progress`
    // gets 0..1 while downloading. On success the installer (or the
    // script that swaps a portable copy, or the updated Flatpak) is running
    // and the app should quit. Error::Code::NotFound: the release is out but
    // not yet where this installer gets it from (Flatpak's repository is
    // published, and cached, after it): worth trying again in a while.
    virtual QFuture<Result<void>> install(const QUrl &package, const QUrl &checksums,
                                          std::function<void(double)> progress) = 0;
};

} // namespace ol
