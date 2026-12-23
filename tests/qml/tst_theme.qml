// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtTest
import OpenLumiere.Ui

Item {
    // Stand-in for the SettingsVm: what Theme reads.
    QtObject {
        id: fakeSettings
        property int revision: 0
        property var values: ({})
        function value(key) { return values[key] }
        function set(key, v) {
            const copy = Object.assign({}, values)
            copy[key] = v
            values = copy
            ++revision
        }
    }

    TestCase {
        name: "Theme"

        function init() {
            fakeSettings.values = {}
            Theme.settings = fakeSettings
        }
        function cleanup() { Theme.settings = null }

        function test_defaultsAreTheOriginalDesign() {
            Theme.settings = null
            compare(Theme.accent.toString(), "#2dd4bf")
            compare(Theme.window.toString(), "#0b0c0f")
            compare(Theme.textOnAccent.toString(), "#0b0c0f")
        }

        function test_basesChangeTheBackgrounds() {
            fakeSettings.set("appearance.theme", "black")
            compare(Theme.window.toString(), "#000000")
            fakeSettings.set("appearance.theme", "graphite")
            compare(Theme.window.toString(), "#1b1c20")
            verify(Theme.luminance(Theme.panel) > Theme.luminance(Qt.color("#121317")))
        }

        function test_ownAccentAndReadableTextOnIt() {
            fakeSettings.set("appearance.accent", "#f5c542") // amber: light
            compare(Theme.accent.toString(), "#f5c542")
            compare(Theme.textOnAccent.toString(), "#0b0c0f")
            fakeSettings.set("appearance.accent", "#5a2d91") // deep violet: dark
            compare(Theme.textOnAccent.toString(), "#ffffff")
            fuzzyCompare(Theme.accentSoft.a, 0.12, 0.01)
        }

        function test_systemAccent() {
            fakeSettings.set("appearance.accent", "system")
            compare(Theme.accent, Theme.system.accent)
        }

        function test_seeThroughPanels() {
            verify(!Theme.translucent)
            verify(!Theme.blur)
            compare(Theme.glass(Theme.bar).a, 1)
            fakeSettings.set("appearance.panelOpacity", 60)
            verify(Theme.translucent)
            verify(Theme.blur) // on by default
            fuzzyCompare(Theme.glass(Theme.bar).a, 0.6, 0.01)
            fuzzyCompare(Theme.menuGlass(Theme.menu).a, 0.85, 0.01) // menus stay readable
            fakeSettings.set("appearance.panelBlur", false)
            verify(!Theme.blur)
            fakeSettings.set("appearance.panelOpacity", 10) // never below 40 %
            fuzzyCompare(Theme.panelOpacity, 0.4, 0.001)
        }

        function test_tintKeepsTheBackgroundsDark() {
            const plain = Theme.panel.toString() // a colour read is live: keep its text
            fakeSettings.set("appearance.tint", "#3f6fd8")
            verify(Theme.panel.toString() !== plain)
            verify(Theme.panel.b > Theme.panel.r)          // bluish
            verify(Theme.luminance(Theme.panel) < 0.03)     // still dark
            fakeSettings.set("appearance.tint", "")
            compare(Theme.panel.toString(), plain)
        }
    }
}
