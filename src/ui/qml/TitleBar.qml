// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenLumiere.Vm

// Top bar drawn over the video: file name, stay-on-top pin and, when the window
// has no system frame, minimize / maximize / close. Dragging it moves the
// window (the system's own move, with edge snapping); double click
// maximizes. It hides with the other controls.
Item {
    id: bar

    required property ActionsVm actions
    required property ShellVm shell
    required property string title
    // "3 / 12" when the file is one of a list; empty otherwise.
    property string position: ""
    required property string stayOnTop
    // The window draws its own frame: show the window buttons.
    property bool windowButtons: false
    property bool maximized: false
    // A newer OpenLumière is out ("0.1.0-beta.3"); empty otherwise.
    property string updateVersion: ""
    signal minimizeRequested()
    signal maximizeRequested()
    signal closeRequested()

    readonly property bool busy: hover.hovered

    implicitHeight: 40

    HoverHandler { id: hover }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 72
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(Theme.window.r, Theme.window.g, Theme.window.b, 0.8) }
            GradientStop { position: 1; color: "transparent" }
        }
    }

    // Drag to move, double click to maximize (on the empty parts).
    DragHandler {
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
        onActiveChanged: if (active && !bar.shell.fullscreen) bar.Window.window.startSystemMove()
    }
    TapHandler {
        enabled: bar.windowButtons && !bar.shell.fullscreen
        onDoubleTapped: bar.maximizeRequested()
    }

    component WindowButton: Button {
        id: wb
        property string iconPath
        property bool danger: false
        implicitWidth: 46
        implicitHeight: 40
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        padding: 0
        ToolTip.visible: hovered
        ToolTip.text: text
        ToolTip.delay: 700
        Accessible.name: text
        background: Rectangle {
            color: wb.hovered ? (wb.danger ? "#e81123" : "#33ffffff") : "transparent"
        }
        contentItem: Item {
            SvgIcon {
                anchors.centerIn: parent
                path: wb.iconPath
                size: 16
                color: wb.hovered && wb.danger ? "white" : Theme.text
            }
        }
    }

    RowLayout {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: bar.implicitHeight
        spacing: 0

        // The title takes the width it needs and elides only when the bar is
        // too narrow; the position follows it.
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 16
            Layout.rightMargin: 12

            FitText {
                id: titleText
                anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                width: Math.min(implicitWidth, parent.width - (positionText.visible ? positionText.implicitWidth + 10 : 0))
                text: bar.title
                elide: Text.ElideRight
                color: Theme.text
                style: Text.Outline
                styleColor: "#80000000"
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }

            Text {
                id: positionText
                objectName: "positionLabel"
                anchors { left: titleText.right; leftMargin: 10; verticalCenter: parent.verticalCenter }
                visible: bar.position.length > 0
                text: bar.position
                color: Theme.textMuted
                style: Text.Outline
                styleColor: "#80000000"
                font.pixelSize: 13
                font.features: { "tnum": 1 }
            }
        }

        // A new version is out: opens its prompt again.
        PillButton {
            id: updateButton
            objectName: "updateButton"
            visible: bar.updateVersion.length > 0
            Layout.rightMargin: 4
            checked: true
            iconPath: Icons.download
            text: qsTr("New version")
            tip: qsTr("OpenLumière %1 is available").arg(bar.updateVersion)
            onClicked: bar.actions.trigger("updates.show")
        }

        // Stay on top. Each click moves to the next mode, and the pin shows
        // which one is on: lying down = normal, upright with a play mark =
        // while playing, upright and lit = always.
        IconButton {
            id: pinButton
            objectName: "pinButton"
            Layout.rightMargin: bar.windowButtons ? 4 : 8
            implicitWidth: 40
            implicitHeight: 36
            readonly property var modeNames: ({
                never: qsTr("Normal"),
                playing: qsTr("While playing"),
                always: qsTr("Always"),
            })
            tip: qsTr("Stay on top: %1 (click to change)").arg(modeNames[bar.stayOnTop] || "")
            iconPath: Icons.pin
            iconSize: 18
            iconRotation: bar.stayOnTop === "never" ? 45 : 0
            accentIcon: bar.stayOnTop === "playing"
            badgePath: bar.stayOnTop === "playing" ? Icons.playFilled : ""
            checked: bar.stayOnTop === "always"
            onClicked: bar.actions.trigger("settings.cycle", "interface.stayOnTop")
        }

        WindowButton {
            visible: bar.windowButtons
            objectName: "minimizeButton"
            text: qsTr("Minimize")
            iconPath: "M5 12h14"
            onClicked: bar.minimizeRequested()
        }
        WindowButton {
            visible: bar.windowButtons && !bar.shell.fullscreen
            objectName: "maximizeButton"
            text: bar.maximized ? qsTr("Restore") : qsTr("Maximize")
            iconPath: bar.maximized ? "M8 8h11v11H8z M5 16V5h11" : "M5 5h14v14H5z"
            onClicked: bar.maximizeRequested()
        }
        WindowButton {
            visible: bar.windowButtons
            objectName: "closeButton"
            danger: true
            text: qsTr("Close")
            iconPath: Icons.close
            onClicked: bar.closeRequested()
        }
    }
}
