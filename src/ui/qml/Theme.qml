// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

pragma Singleton

import QtQuick

// Colours and sizes of the D2 design. The colours follow Options ›
// Appearance: a base (dark, pure black, graphite), the accent (one of ours,
// the system's or the user's own) and an optional tint mixed into the
// backgrounds, which always stay dark next to the video.
QtObject {
    id: theme

    // The SettingsVm, set by Main.qml (tests may leave it unset: defaults).
    property var settings: null

    function setting(key, fallback) {
        if (!settings)
            return fallback
        const v = (settings.revision, settings.value(key))
        return v === undefined || v === null ? fallback : v
    }

    readonly property string base: setting("appearance.theme", "dark")
    readonly property string accentSetting: setting("appearance.accent", "#2dd4bf")
    readonly property string tintSetting: setting("appearance.tint", "")
    // Panels that float over the video: 0.4..1. Below 1 the video fills the
    // window under them.
    readonly property real panelOpacity: Math.max(0.4, Math.min(1, setting("appearance.panelOpacity", 100) / 100))
    readonly property bool translucent: panelOpacity < 0.999
    readonly property bool blur: translucent && setting("appearance.panelBlur", true) === true

    // A panel's background at the chosen opacity. Menus never go below 85 %:
    // they may open over anything.
    function glass(c) { return Qt.rgba(c.r, c.g, c.b, panelOpacity) }
    function menuGlass(c) { return Qt.rgba(c.r, c.g, c.b, Math.max(0.85, panelOpacity)) }

    readonly property SystemPalette system: SystemPalette { colorGroup: SystemPalette.Active }

    // The base palettes: backgrounds from the window to what is selected.
    readonly property var bases: ({
        dark:     { window: "#0b0c0f", bar: "#15161a", panel: "#121317", line: "#23252b", rowLine: "#1d1f24",
                    track: "#2c2f36", control: "#1c1e23", hover: "#23252b", selected: "#2c3038", menu: "#1c1e23" },
        black:    { window: "#000000", bar: "#050506", panel: "#000000", line: "#1a1b1f", rowLine: "#121316",
                    track: "#26282e", control: "#101114", hover: "#1a1c20", selected: "#24272d", menu: "#0c0d10" },
        graphite: { window: "#1b1c20", bar: "#25272c", panel: "#222429", line: "#34373e", rowLine: "#2c2f35",
                    track: "#3d4048", control: "#2c2e34", hover: "#363940", selected: "#41454d", menu: "#2c2e34" }
    })
    readonly property var basePalette: bases[base] || bases.dark

    // Mixes a little of the tint into a background.
    function tinted(c) {
        if (tintSetting.length === 0)
            return c
        const t = Qt.color(tintSetting)
        return Qt.tint(c, Qt.rgba(t.r, t.g, t.b, 0.10))
    }

    readonly property color accent: accentSetting === "system"
                                    ? system.accent
                                    : Qt.color(accentSetting)
    readonly property color accentSoft: Qt.rgba(accent.r, accent.g, accent.b, 0.12)
    // Text on the accent: whichever of dark or white contrasts more (they
    // tie at a luminance of about 0.18).
    readonly property color textOnAccent: luminance(accent) > 0.18 ? "#0b0c0f" : "#ffffff"

    function luminance(c) {
        const lin = v => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * lin(c.r) + 0.7152 * lin(c.g) + 0.0722 * lin(c.b)
    }

    readonly property color window: tinted(basePalette.window)
    readonly property color bar: tinted(basePalette.bar)
    readonly property color panel: tinted(basePalette.panel)
    readonly property color line: tinted(basePalette.line)
    readonly property color rowLine: tinted(basePalette.rowLine)
    readonly property color track: tinted(basePalette.track)
    readonly property color control: tinted(basePalette.control)
    readonly property color hover: tinted(basePalette.hover)
    readonly property color selected: tinted(basePalette.selected)
    readonly property color menu: tinted(basePalette.menu)

    readonly property color text: "#e8e9ec"
    readonly property color textDim: "#b4b8c0"
    readonly property color textMuted: "#9ca0a9"

    readonly property int fontSize: 13
    readonly property int smallFontSize: 12
    readonly property int buttonSize: 44
    readonly property int panelWidth: 360
    // How long the pointer may rest before controls and cursor hide.
    readonly property int idleMs: 1000
}
