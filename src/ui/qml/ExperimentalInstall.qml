// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The two ways to install OpenLumière Experimental next to this app: the
// software centre (not every system has one that takes Flatpak files) or a
// command to paste in a terminal, which always works.
ColumnLayout {
    id: box

    // UpdatesVm (or anything with experimentalCommand and experimentalInstall).
    property var updates
    property var actions

    spacing: 8

    component SmallButton: Button {
        id: button
        property bool primary: false
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        opacity: enabled ? 1 : 0.5
        background: Rectangle {
            implicitHeight: 30
            radius: 8
            color: button.primary ? (button.hovered ? Qt.lighter(Theme.accent, 1.1) : Theme.accent)
                                  : (button.hovered ? Theme.hover : Theme.control)
            border.color: button.primary ? Theme.accent : Theme.track
        }
        contentItem: Text {
            text: button.text
            color: button.primary ? Theme.textOnAccent : Theme.text
            font.pixelSize: Theme.fontSize
            font.weight: button.primary ? Font.DemiBold : Font.Normal
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            leftPadding: 12
            rightPadding: 12
        }
    }

    SmallButton {
        objectName: "openSoftwareCentre"
        primary: true
        text: qsTr("Open the software centre")
        enabled: box.updates && box.updates.experimentalInstall !== "opening"
        onClicked: box.actions.trigger("updates.installExperimental")
    }
    Text {
        objectName: "softwareCentreText"
        Layout.fillWidth: true
        text: !box.updates ? ""
            : box.updates.experimentalInstall === "opened"
              ? qsTr("Press “Install” there. If it asks which program to open the file with instead, close it and use the command below.")
              : box.updates.experimentalInstall === "failed"
                ? qsTr("The software centre could not be opened: use the command below.")
                : qsTr("It shows its install window, if your system has one that installs Flatpak apps.")
        color: Theme.textDim
        font.pixelSize: Theme.smallFontSize
        wrapMode: Text.WordWrap
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 4
        text: qsTr("Or paste this in a terminal:")
        color: Theme.text
        font.pixelSize: Theme.fontSize
        wrapMode: Text.WordWrap
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: command.implicitHeight + 16
            radius: 6
            color: Theme.control
            border.color: Theme.track
            TextEdit {
                id: command
                objectName: "experimentalCommand"
                anchors { fill: parent; margins: 8 }
                text: box.updates ? box.updates.experimentalCommand : ""
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.WrapAnywhere
                color: Theme.text
                selectionColor: Theme.accentSoft
                font.family: "monospace"
                font.pixelSize: Theme.smallFontSize
            }
        }
        SmallButton {
            id: copyButton
            objectName: "copyCommand"
            property bool copied: false
            text: copied ? qsTr("Copied") : qsTr("Copy")
            onClicked: {
                command.selectAll()
                command.copy()
                command.deselect()
                copied = true
                copiedTimer.restart()
            }
            Timer { id: copiedTimer; interval: 2500; onTriggered: copyButton.copied = false }
        }
    }
}
