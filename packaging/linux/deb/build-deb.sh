#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The Debian package, built against Debian's own Qt and mpv (Debian 13 or
# newer: Qt 6.8, libmpv 0.40). Runs inside a debian:trixie container:
#   build-deb.sh <engine zip> <output dir>
# from the source tree. Builds, runs the tests, and writes
# openlumiere_<version>_amd64.deb. The subtitle engine goes to
# /usr/lib/openlumiere/subhunter-engine (a separate program, see
# docs on licences).
set -euo pipefail

engine_zip="$(realpath "${1:?engine zip}")"
out="$(realpath -m "${2:?output dir}")"
src="$(pwd)"

export DEBIAN_FRONTEND=noninteractive LANG=C.UTF-8 LC_ALL=C.UTF-8
apt-get update -qq
# Build tools, Qt and mpv development files, and the QML modules the app
# and its tests import (Debian ships each one in its own package).
qml_modules="qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates
    qml6-module-qtquick-layouts qml6-module-qtquick-window qml6-module-qtquick-dialogs
    qml6-module-qtquick-effects qml6-module-qtquick-shapes qml6-module-qtcore
    qml6-module-qtqml-workerscript"
apt-get install -y -qq --no-install-recommends \
    build-essential cmake ninja-build pkg-config file unzip dpkg-dev \
    qt6-base-dev qt6-declarative-dev qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
    libqt6opengl6-dev libqt6sql6-sqlite qt6-qpa-plugins libmpv-dev \
    qml6-module-qttest $qml_modules >/dev/null

build="$src/build-deb"
stage="$build/stage"
rm -rf "$stage"
# CMake says the version ("OpenLumière 0.1.0-beta.7+dev.130 (id)"); a
# build-number file (CI) adds the build.
configure=$(cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr)
version=$(echo "$configure" | sed -n 's/^-- OpenLumi[^ ]* \([0-9][^ ]*\) (.*/\1/p' | head -1)
test -n "$version"
cmake --build "$build" -- -k 0
QT_QPA_PLATFORM=offscreen ctest --test-dir "$build" --output-on-failure -j"$(nproc)"
DESTDIR="$stage" cmake --install "$build" >/dev/null

# The subtitle engine, as published by SubHunter (its own program).
mkdir -p "$stage/usr/lib/openlumiere"
unzip -q "$engine_zip" -d "$stage/usr/lib/openlumiere"
test -x "$stage/usr/lib/openlumiere/subhunter-engine/subhunter-engine"

# Debian order: 0.1.0-beta.7 → 0.1.0~beta.7 (before 0.1.0), and a build of
# main 0.1.0-beta.7+dev.130 → 0.1.0~beta.7+dev.130 (after beta.7).
debversion=$(echo "$version" | sed 's/-/~/')

# Shared libraries the binary links, as Debian package names; plus what
# the linker cannot see: the QML modules, the platform plugins, SQLite.
mkdir -p "$build/debian"
printf 'Source: openlumiere\n\nPackage: openlumiere\nArchitecture: amd64\n' > "$build/debian/control"
shlibs=$(cd "$build" && dpkg-shlibdeps -O -e"$stage/usr/bin/openlumiere" 2>/dev/null | sed 's/^shlibs:Depends=//')
extra="libqt6sql6-sqlite, qt6-qpa-plugins, qt6-wayland, libxcb-cursor0, $(echo $qml_modules | tr ' ' '\n' | sort -u | paste -sd, | sed 's/,/, /g')"

size=$(du -sk "$stage" | cut -f1)
mkdir -p "$stage/DEBIAN"
cat > "$stage/DEBIAN/control" <<CONTROL
Package: openlumiere
Version: $debversion
Section: video
Priority: optional
Architecture: amd64
Maintainer: OpenLumière <https://github.com/Hyzokaaa/openlumiere>
Installed-Size: $size
Depends: $shlibs, $extra
Recommends: xdg-desktop-portal
Homepage: https://hyzokaaa.github.io/openlumiere
Description: video player that finds and syncs subtitles
 OpenLumière plays your videos and finds subtitles for them online, then
 syncs them to the audio. Resume where you left off, a playlist of the
 folder, keyboard and mouse shortcuts you can change, themes.
CONTROL

mkdir -p "$out"
deb="$out/openlumiere_${debversion}_amd64.deb"
dpkg-deb --root-owner-group -Zxz --build "$stage" "$deb" >/dev/null
echo "built $deb"
dpkg-deb -I "$deb" | sed -n '/Package:/,$p'
du -h "$deb"
