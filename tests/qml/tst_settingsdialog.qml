// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtTest
import OpenLumiere.Ui
import OpenLumiere.Vm

Item {
    id: root
    width: 900
    height: 600

    ToolTip { id: tip; text: "a tooltip"; parent: Overlay.overlay }

    SettingsDialog {
        id: dialog
        parent: Overlay.overlay
        settings: testSettings
        actions: testActions
        updates: testUpdates
        keymap: testKeymap
    }

    TestCase {
        name: "SettingsDialog"
        when: windowShown

        function init() {
            dialog.category = "interface"
            dialog.open()
            tryVerify(() => dialog.opened)
        }
        function cleanup() {
            dialog.close()
            tryVerify(() => !dialog.visible)
        }

        // Every row has one (hidden unless its setting takes any colour).
        function visibleOwnSwatch(item) {
            if (!item || !item.visible)
                return null
            if (item.objectName === "swatch_own")
                return item
            for (let i = 0; i < item.children.length; ++i) {
                const found = visibleOwnSwatch(item.children[i])
                if (found)
                    return found
            }
            return null
        }

        function test_showsTheCategory() {
            const list = findChild(dialog.contentItem, "settingsList")
            tryCompare(list, "count", 4) // language, stay on top, title bar, single window
        }

        function test_updatesCanBeCheckedFromThere() {
            const list = findChild(dialog.contentItem, "settingsList")
            dialog.category = "updates"
            tryCompare(list, "count", 2) // tell me, experimental versions
            const button = findChild(list.footerItem, "checkUpdatesButton")
            verify(button)
            tryVerify(() => findChild(list.footerItem, "updatesRow").visible && button.enabled)
            const status = findChild(list.footerItem, "checkUpdatesStatus")
            const before = button.text
            compare(status.text, dialog.updateStatus)
            verify(isNaN(testUpdates.lastChecked))
            mouseClick(button)
            tryVerify(() => !testUpdates.checking && !isNaN(testUpdates.lastChecked))
            compare(button.text, before) // nothing newer: still the check
            verify(button.enabled)
            if (fixture.shotsDir.length > 0)
                grabImage(dialog.contentItem).save(fixture.shotsDir + "/updates.png")

            // Something newer: the button shows it, out of the dialog's way.
            fixture.announceUpdate()
            tryVerify(() => testUpdates.available)
            verify(status.text.indexOf("0.1.0-beta.3") >= 0)
            verify(button.text !== before)
            if (fixture.shotsDir.length > 0)
                grabImage(dialog.contentItem).save(fixture.shotsDir + "/updates-new.png")
            mouseClick(button)
            tryVerify(() => !dialog.visible)
            verify(testUpdates.promptVisible)
            dialog.open()
            tryVerify(() => dialog.opened)
            dialog.category = "interface"
            tryVerify(() => !findChild(list.footerItem, "updatesRow").visible)
        }

                function test_searchFindsAcrossCategories() {
            const search = findChild(dialog.contentItem, "settingsSearch")
            search.text = "idioma"
            const list = findChild(dialog.contentItem, "settingsList")
            // Interface language and the two subtitle languages.
            tryCompare(list, "count", 3)
        }

        function test_tooltipsAreNotOpenPopups() {
            dialog.close()
            tryVerify(() => !dialog.visible)
            verify(!fixture.popupOpen(root))
            tip.open()
            tryVerify(() => tip.opened)
            verify(!fixture.popupOpen(root)) // takes no clicks or wheel turns
            tip.close()
        }

        function test_wheelStaysInOpenPopups() {
            // The dialog is open: the wheel scrolls it, not the volume.
            verify(fixture.popupOpen(root))
            dialog.category = "subtitles"
            const combo = findChild(dialog.contentItem, "choiceList")
            tryVerify(() => combo && combo.visible)
            combo.popup.open()
            tryVerify(() => combo.popup.opened)
            verify(fixture.popupOpen(root))
            combo.popup.close()
            dialog.close()
            tryVerify(() => !dialog.visible && !combo.popup.visible)
            tryVerify(() => !fixture.popupOpen(root))
            dialog.category = "interface"
        }

        function test_longListsAreADropDown() {
            dialog.category = "subtitles"
            const combo = findChild(dialog.contentItem, "choiceList")
            tryVerify(() => combo && combo.visible)
            compare(combo.currentText, "Same as the interface")
            combo.currentIndex = 1
            combo.activated(1)
            compare(testSettings.settings("", "subtitles")[0].value, "spa")
            testActions.trigger("settings.set", { key: "subtitles.language", value: "" })
            dialog.category = "interface"
        }

        function test_choosingAChoiceChangesTheSetting() {
            const list = findChild(dialog.contentItem, "settingsList")
            tryVerify(() => list.itemAtIndex(0) !== null)
            compare(list.itemAtIndex(0).modelData.key, "ui.language")
            testActions.trigger("settings.set", { key: "ui.language", value: "" })
            compare(list.itemAtIndex(0).value, "")
            testActions.trigger("settings.set", { key: "ui.language", value: "es" })
            compare(list.itemAtIndex(0).value, "es")
            testActions.trigger("settings.set", { key: "ui.language", value: "" })
        }

        function commandRow(title) {
            const list = findChild(dialog.contentItem, "commandList")
            for (let i = 0; i < list.count; ++i)
                if (list.itemAt(i).modelData.title === title)
                    return list.itemAt(i)
            return null
        }

        function test_keyboardPageChangesShortcuts() {
            fixture.resetKeymap()
            dialog.category = "keyboard"
            const list = findChild(dialog.contentItem, "settingsList")
            tryVerify(() => findChild(list.footerItem, "drawnKeyboard") !== null)
            tryVerify(() => commandRow("Statistics") !== null)
            const stats = commandRow("Statistics")
            compare(stats.modelData.inputs.length, 1)  // I
            verify(!stats.modelData.changed)
            const resetAll = findChild(list.footerItem, "resetAllShortcuts")
            verify(!resetAll.enabled)

            // Add Ctrl+T: free, so it is taken at once.
            findChild(stats, "addShortcut").clicked()
            const popup = findChild(dialog.contentItem, "capturePopup")
            tryVerify(() => popup.opened && testKeymap.capturing)
            fixture.pressKey(Qt.Key_T, Qt.ControlModifier)
            tryVerify(() => !popup.visible)
            tryVerify(() => commandRow("Statistics").modelData.inputs.length === 2)
            verify(commandRow("Statistics").modelData.changed)
            verify(resetAll.enabled)
            compare(testActions.shortcut("view.toggleStats"), "I") // menus keep the first

            // F is fullscreen's: it asks first.
            findChild(commandRow("Statistics"), "addShortcut").clicked()
            tryVerify(() => popup.opened)
            fixture.pressKey(Qt.Key_F)
            const conflict = findChild(popup.contentItem, "captureConflict")
            tryVerify(() => conflict.visible)
            verify(conflict.text.indexOf("Fullscreen") >= 0)
            if (fixture.shotsDir.length > 0)
                grabImage(root).save(fixture.shotsDir + "/keyboard-conflict.png")
            // Another key instead.
            verify(testKeymap.capturing)
            fixture.pressKey(Qt.Key_M)  // mute's: asks about that one now
            tryVerify(() => conflict.text.indexOf("Mute") >= 0)
            fixture.pressKey(Qt.Key_F)
            tryVerify(() => conflict.text.indexOf("Fullscreen") >= 0)
            mouseClick(findChild(popup.contentItem, "replaceShortcut"))
            tryVerify(() => !popup.visible)
            tryVerify(() => commandRow("Statistics").modelData.inputs.length === 3)
            verify(commandRow("Fullscreen").modelData.changed)
            compare(testKeymap.usedBy("F"), "Statistics")

            // Escape while it asks: nothing changes.
            findChild(commandRow("Statistics"), "addShortcut").clicked()
            tryVerify(() => popup.opened)
            fixture.pressKey(Qt.Key_Q)
            tryVerify(() => conflict.visible)
            fixture.pressKey(Qt.Key_Escape)
            tryVerify(() => !popup.visible && !testKeymap.capturing)
            compare(testKeymap.usedBy("Q"), "Quit")

            // Escape gives up without changing anything.
            findChild(commandRow("Mute"), "addShortcut").clicked()
            tryVerify(() => popup.opened)
            fixture.pressKey(Qt.Key_Escape)
            tryVerify(() => !popup.visible && !testKeymap.capturing)
            compare(commandRow("Mute").modelData.inputs.length, 1)

            if (fixture.shotsDir.length > 0) {
                list.positionViewAtEnd()
                wait(100)
                grabImage(root).save(fixture.shotsDir + "/keyboard.png")
                list.positionViewAtBeginning()
            }
            resetAll.clicked()
            tryVerify(() => !commandRow("Statistics").modelData.changed)
            compare(testKeymap.usedBy("F"), "Fullscreen")
            verify(!resetAll.enabled)
        }

        function test_searchFindsShortcuts() {
            fixture.resetKeymap()
            const search = findChild(dialog.contentItem, "settingsSearch")
            search.text = "subtitle"
            const list = findChild(dialog.contentItem, "settingsList")
            tryVerify(() => findChild(list.footerItem, "commandList") !== null)
            verify(findChild(list.footerItem, "commandList").count > 0)
            verify(!findChild(list.footerItem, "drawnKeyboard").visible)
            search.text = "zzzz no such thing"
            tryVerify(() => findChild(list.footerItem, "commandList") === null)
            search.text = ""
        }

        function test_subtitleAppearanceShowsWhatItDoes() {
            dialog.category = "subtitleStyle"
            const list = findChild(dialog.contentItem, "settingsList")
            const preview = findChild(dialog.contentItem, "subtitlePreview")
            tryVerify(() => preview.visible)
            const text = findChild(preview, "previewText")
            const before = text.font.pixelSize
            testActions.trigger("settings.set", { key: "subtitleStyle.size", value: 150 })
            tryVerify(() => text.font.pixelSize > before * 1.4)
            testActions.trigger("settings.set", { key: "subtitleStyle.color", value: "#ffe94d" })
            tryCompare(text, "color", "#ffe94d")
            // Colours as swatches (in the colour rows only).
            let swatchRows = 0
            for (let i = 0; i < list.count; ++i) {
                list.positionViewAtIndex(i, ListView.Contain)
                const item = list.itemAtIndex(i)
                const swatches = item ? findChild(item, "colorSwatches") : null
                if (swatches && swatches.visible)
                    ++swatchRows
            }
            compare(swatchRows, 2)
            list.positionViewAtBeginning()
            if (fixture.shotsDir.length > 0) {
                testActions.trigger("settings.set", { key: "subtitleStyle.background", value: "translucent" })
                wait(150)
                grabImage(root).save(fixture.shotsDir + "/options-subtitle-style.png")
                list.positionViewAtEnd()
                wait(150)
                grabImage(root).save(fixture.shotsDir + "/options-subtitle-style-2.png")
                list.positionViewAtBeginning()
            }
            testActions.trigger("settings.set", { key: "subtitleStyle.size", value: 100 })
            testActions.trigger("settings.set", { key: "subtitleStyle.color", value: "#ffffff" })
            testActions.trigger("settings.set", { key: "subtitleStyle.background", value: "none" })
            dialog.category = "interface"
            tryVerify(() => !preview.visible)
        }

        function test_changingAValueKeepsTheListWhereItIs() {
            dialog.category = "subtitleStyle"
            const list = findChild(dialog.contentItem, "settingsList")
            tryVerify(() => list.count > 5)
            list.positionViewAtEnd()
            wait(50)
            const y = list.contentY
            verify(y > 0)
            testActions.trigger("settings.set", { key: "subtitleStyle.raise", value: 12 })
            testActions.trigger("settings.set", { key: "subtitleStyle.background", value: "solid" })
            wait(50)
            compare(list.contentY, y)
            // And the rows show the new values.
            let found = false
            for (let i = 0; i < list.count; ++i) {
                const item = list.itemAtIndex(i)
                if (item && item.modelData.key === "subtitleStyle.raise") {
                    compare(item.value, 12)
                    found = true
                }
            }
            verify(found)
            testActions.trigger("settings.set", { key: "subtitleStyle.raise", value: 0 })
            testActions.trigger("settings.set", { key: "subtitleStyle.background", value: "none" })
            list.positionViewAtBeginning()
        }

        function test_restoreDefaultsAsksFirst() {
            dialog.category = "subtitleStyle"
            const section = findChild(dialog.contentItem, "restoreSection")
            const all = findChild(dialog.contentItem, "restoreAllSettings")
            testActions.trigger("settings.set", { key: "subtitleStyle.size", value: 140 })
            testActions.trigger("settings.set", { key: "interface.stayOnTop", value: "always" })
            tryVerify(() => section.enabled && all.enabled)
            mouseClick(section)
            const confirm = findChild(dialog, "confirmRestore")
            tryVerify(() => confirm.opened)
            if (fixture.shotsDir.length > 0)
                grabImage(root).save(fixture.shotsDir + "/options-restore.png")
            mouseClick(findChild(confirm.contentItem, "confirmRestoreButton"))
            tryVerify(() => !confirm.visible)
            compare(testSettings.value("subtitleStyle.size"), 100)
            compare(testSettings.value("interface.stayOnTop"), "always") // another section
            verify(!section.enabled)
            verify(all.enabled)
            all.clicked()
            tryVerify(() => confirm.opened)
            mouseClick(findChild(confirm.contentItem, "confirmRestoreButton"))
            tryVerify(() => !confirm.visible)
            tryVerify(() => !all.enabled)
            compare(testSettings.value("interface.stayOnTop"), "never")
            dialog.category = "interface"
        }

        function test_zzScreenshots() {
            if (fixture.shotsDir.length === 0)
                skip("OL_QML_SHOTS not set")
            wait(150)
            grabImage(root).save(fixture.shotsDir + "/options.png")
            findChild(dialog.contentItem, "settingsSearch").text = "bateria"
            wait(150)
            grabImage(root).save(fixture.shotsDir + "/options-search.png")
            findChild(dialog.contentItem, "settingsSearch").text = ""
            dialog.category = "updates"
            wait(150)
            grabImage(root).save(fixture.shotsDir + "/options-updates.png")
            dialog.category = "keyboard"
            wait(150)
            grabImage(root).save(fixture.shotsDir + "/options-keyboard.png")
            dialog.category = "subtitles"
            wait(150)
            grabImage(root).save(fixture.shotsDir + "/options-subtitles.png")
            const combo = findChild(dialog.contentItem, "choiceList")
            combo.popup.open()
            wait(250)
            grabImage(root).save(fixture.shotsDir + "/options-subtitles-open.png")
            combo.popup.close()

            // Appearance: the dialog itself shows the colours chosen.
            Theme.settings = testSettings
            dialog.category = "appearance"
            wait(150)
            grabImage(root).save(fixture.shotsDir + "/options-appearance.png")
            testActions.trigger("settings.set", { key: "appearance.theme", value: "graphite" })
            testActions.trigger("settings.set", { key: "appearance.accent", value: "#f06aa8" })
            testActions.trigger("settings.set", { key: "appearance.tint", value: "#9a5fd8" })
            wait(150)
            grabImage(root).save(fixture.shotsDir + "/options-appearance-graphite.png")
            testActions.trigger("settings.set", { key: "appearance.theme", value: "black" })
            testActions.trigger("settings.set", { key: "appearance.accent", value: "#f5c542" })
            testActions.trigger("settings.set", { key: "appearance.tint", value: "" })
            const own = visibleOwnSwatch(findChild(dialog.contentItem, "settingsList"))
            verify(own)
            mouseClick(own)
            wait(250)
            grabImage(root).save(fixture.shotsDir + "/options-appearance-picker.png")
            keyClick(Qt.Key_Escape) // closes the picker
            testActions.trigger("settings.restoreDefaults", "appearance")
            Theme.settings = null
        }
    }
}
