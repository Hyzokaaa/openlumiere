// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "result.h"

#include <QByteArray>
#include <QFuture>
#include <QList>
#include <QString>

#include <optional>

namespace ol {

// A file published with a version.
struct ReleaseAsset
{
    QString name; // "OpenLumiere-0.1.0-beta.4-windows-x64-setup.exe"
    QString url;  // its download address

    friend bool operator==(const ReleaseAsset &, const ReleaseAsset &) = default;
};

// One published version of OpenLumière.
struct ReleaseInfo
{
    QString tag;     // "v0.1.0-beta.2"; "experimental" for the newest build of main
    QString pageUrl; // where to read about it and download it
    bool prerelease = false;
    bool draft = false;
    QList<ReleaseAsset> assets;
    QString name; // "OpenLumière 0.1.0-beta.2"; the experimental one names its version only here
};

// The list of published versions. Implemented over the network in
// src/platform and by a fake in tests.
class IReleaseFeed
{
public:
    virtual ~IReleaseFeed() = default;

    // Newest first, as published. Never blocks.
    virtual QFuture<Result<QList<ReleaseInfo>>> fetch() = 0;
};

// Reads the answer of GitHub's "list releases" API.
Result<QList<ReleaseInfo>> parseGitHubReleases(const QByteArray &json);

// Reads GitHub's public releases feed (releases.atom): the fallback when
// the API refuses (it allows 60 requests an hour per address, and many
// people may share one). It names no files: these are the ones CI
// publishes, under the names it gives them. Drafts never appear in it.
Result<QList<ReleaseInfo>> parseGitHubReleasesAtom(const QByteArray &xml);

// The SHA-256 (lowercase hex) that a SHA256SUMS file ("<hash>  <name>" per
// line) gives for `fileName`, if any.
std::optional<QByteArray> checksumFor(const QByteArray &sums, const QString &fileName);

} // namespace ol
