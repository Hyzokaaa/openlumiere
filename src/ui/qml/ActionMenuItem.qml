// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import OpenLumiere.Vm

// Menu entry bound to an action: title, shortcut and enabled state come
// from ActionsVm; triggering goes through it too.
MenuItem {
    id: item

    // Taken from the containing StyledMenu unless set.
    property ActionsVm actions: menu && menu.actions !== undefined ? menu.actions : null
    property string actionId
    property var arg: undefined
    readonly property bool bound: actions !== null && actionId.length > 0
    property string label: bound ? (actions.language, actions.title(actionId)) : ""
    property string shortcutText: bound ? actions.shortcut(actionId, arg) : ""
    // Bumped by the menu when it opens, so enabled is re-read.
    property int revision: menu && menu.revision !== undefined ? menu.revision : 0
    // A check mark that follows state (checkable would toggle on its own).
    property bool markable: false
    property bool marked: false

    text: label
    // Plain items (submenu entries) are always enabled.
    enabled: !bound || (revision >= 0 && actions.isEnabled(actionId))
    implicitHeight: 32
    onTriggered: if (bound) actions.trigger(actionId, arg)
    ToolTip.visible: hovered && labelText.truncated
    ToolTip.text: text
    ToolTip.delay: 500

    background: Rectangle {
        radius: 6
        color: item.highlighted ? Theme.selected : "transparent"
    }

    indicator: Item {
        x: 8
        width: 16
        height: item.height
        SvgIcon {
            visible: item.marked
            anchors.centerIn: parent
            path: Icons.check
            size: 14
            color: Theme.accent
        }
    }

    arrow: Text {
        x: item.width - width - 10
        anchors.verticalCenter: parent.verticalCenter
        visible: item.subMenu !== null
        text: "›"
        color: Theme.textMuted
        font.pixelSize: 16
    }

    contentItem: Item {
        implicitWidth: labelText.implicitWidth + shortcutLabel.implicitWidth + 64
        Text {
            id: labelText
            anchors.left: parent.left
            anchors.leftMargin: item.markable ? 22 : 4
            anchors.right: shortcutLabel.left
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            text: item.text
            // Long file names and track titles: their ends tell them apart
            // ("…E01.mkv", "…E02.mkv"); pointing at one shows it all.
            elide: Text.ElideMiddle
            color: item.enabled ? Theme.text : Theme.textMuted
            font.pixelSize: Theme.fontSize
        }
        Text {
            id: shortcutLabel
            anchors.right: parent.right
            anchors.rightMargin: item.subMenu ? 16 : 4
            anchors.verticalCenter: parent.verticalCenter
            text: item.shortcutText
            color: Theme.textMuted
            font.pixelSize: Theme.smallFontSize
        }
    }
}
