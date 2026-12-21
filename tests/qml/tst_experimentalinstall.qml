// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtTest
import OpenLumiere.Ui

Rectangle {
    id: root
    width: 560
    height: 260
    color: Theme.panel

    // Stand-ins: what Options passes, without a real installer.
    QtObject {
        id: fakeUpdates
        property string experimentalInstall: ""
        property string experimentalCommand: "flatpak install --user https://hyzokaaa.github.io/openlumiere/openlumiere-experimental.flatpakref"
    }
    QtObject {
        id: fakeActions
        property var triggered: []
        function trigger(id) { triggered = triggered.concat([id]) }
    }

    ExperimentalInstall {
        id: box
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 20 }
        updates: fakeUpdates
        actions: fakeActions
    }

    TextEdit { id: pasteTarget; visible: false }

    TestCase {
        name: "ExperimentalInstall"
        when: windowShown

        function init() {
            fakeUpdates.experimentalInstall = ""
            fakeActions.triggered = []
        }

        function child(name) {
            const item = findChild(box, name)
            verify(item, name)
            return item
        }

        function test_softwareCentre() {
            mouseClick(child("openSoftwareCentre"))
            compare(fakeActions.triggered, ["updates.installExperimental"])
            fakeUpdates.experimentalInstall = "opened"
            verify(child("softwareCentreText").text.indexOf("command below") >= 0)
            fakeUpdates.experimentalInstall = "failed"
            compare(child("softwareCentreText").text, "The software centre could not be opened: use the command below.")
        }

        function test_copyTheCommand() {
            compare(child("experimentalCommand").text, fakeUpdates.experimentalCommand)
            const copy = child("copyCommand")
            compare(copy.text, "Copy")
            mouseClick(copy)
            compare(copy.text, "Copied")
            pasteTarget.text = ""
            pasteTarget.paste()
            compare(pasteTarget.text, fakeUpdates.experimentalCommand)
            tryCompare(copy, "text", "Copy", 4000)
        }

        function test_zzScreenshots() {
            if (fixture.shotsDir.length === 0)
                skip("OL_QML_SHOTS not set")
            waitForRendering(root)
            grabImage(root).save(fixture.shotsDir + "/experimental-install.png")
            fakeUpdates.experimentalInstall = "opened"
            mouseClick(child("copyCommand"))
            waitForRendering(root)
            grabImage(root).save(fixture.shotsDir + "/experimental-install-opened.png")
        }
    }
}
