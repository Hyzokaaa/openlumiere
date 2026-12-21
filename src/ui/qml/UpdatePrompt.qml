// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenLumiere.Vm

// Small card announcing a new version. It does not block the window, and
// the checker keeps it away from a playing video. Escape is "Not now".
Rectangle {
    id: card

    required property ActionsVm actions
    required property UpdatesVm updates

    width: 380
    implicitHeight: column.implicitHeight + 36
    radius: 12
    color: Theme.menu
    border.color: Theme.track
    opacity: updates.promptVisible ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 180 } }

    // Clicks on the card stay on the card.
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }

    component CardButton: Button {
        id: cb
        property bool primary: false
        implicitHeight: 34
        leftPadding: 14
        rightPadding: 14
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        background: Rectangle {
            radius: 8
            color: cb.primary ? (cb.hovered ? Qt.lighter(Theme.accent, 1.12) : Theme.accent)
                              : (cb.hovered ? Theme.hover : Theme.control)
            border.width: cb.primary ? 0 : 1
            border.color: Theme.track
        }
        contentItem: Text {
            text: cb.text
            color: cb.primary ? Theme.textOnAccent : Theme.text
            font.pixelSize: Theme.fontSize
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 18 }
        spacing: 14

        RowLayout {
            spacing: 12
            Rectangle {
                Layout.alignment: Qt.AlignTop
                implicitWidth: 36
                implicitHeight: 36
                radius: 18
                color: Theme.accentSoft
                SvgIcon {
                    anchors.centerIn: parent
                    path: Icons.download
                    size: 20
                    color: Theme.accent
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Text {
                    objectName: "updateTitle"
                    Layout.fillWidth: true
                    text: qsTr("OpenLumière %1 is available").arg(card.updates.version)
                    wrapMode: Text.Wrap
                    color: Theme.text
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                Text {
                    objectName: "updateText"
                    Layout.fillWidth: true
                    text: card.updates.downloading
                          ? qsTr("Downloading… %1 %").arg(Math.round(card.updates.progress * 100))
                          : card.updates.waiting
                            ? qsTr("It is still being published. It will install by itself in a few minutes; OpenLumière will then close and open again.")
                          : card.updates.failed
                            ? qsTr("It could not be installed. You can try again or download it from its page.")
                            : card.updates.installable
                              ? qsTr("You have %1. OpenLumière will close, update and open again.").arg(card.updates.currentVersion)
                              : qsTr("You have %1. See what is new and download it from its page.").arg(card.updates.currentVersion)
                    wrapMode: Text.Wrap
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSize
                }
                // While the new version downloads.
                Rectangle {
                    objectName: "updateProgress"
                    visible: card.updates.downloading
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    implicitHeight: 4
                    radius: 2
                    color: Theme.track
                    Rectangle {
                        width: parent.width * card.updates.progress
                        height: parent.height
                        radius: 2
                        color: Theme.accent
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text {
                objectName: "skipLink"
                Layout.fillWidth: true
                text: qsTr("Skip this version")
                color: skipHover.hovered ? Theme.text : Theme.textMuted
                font.pixelSize: Theme.smallFontSize
                font.underline: skipHover.hovered
                HoverHandler { id: skipHover; cursorShape: Qt.PointingHandCursor }
                TapHandler { onTapped: card.actions.trigger("updates.skip") }
            }
            CardButton {
                objectName: "notNowButton"
                text: qsTr("Not now")
                onClicked: card.actions.trigger("updates.dismiss")
            }
            CardButton {
                objectName: "downloadButton"
                visible: !card.updates.installable || card.updates.failed
                primary: !card.updates.installable
                text: qsTr("Download")
                onClicked: card.actions.trigger("updates.open")
            }
            CardButton {
                objectName: "installButton"
                visible: card.updates.installable
                enabled: !card.updates.downloading
                primary: true
                // While waiting, a click tries right away.
                text: card.updates.failed || card.updates.waiting ? qsTr("Try again") : qsTr("Update now")
                onClicked: card.actions.trigger("updates.install")
            }
        }
    }
}
