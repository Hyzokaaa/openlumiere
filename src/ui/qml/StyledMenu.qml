// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import OpenLumiere.Vm

Menu {
    id: menu

    property ActionsVm actions: null
    // ActionMenuItems bind to it to refresh their enabled state.
    property int revision: 0
    onAboutToShow: revision += 1

    padding: 6
    implicitWidth: Math.max(220, contentItem.implicitWidth + leftPadding + rightPadding)

    background: Rectangle {
        implicitWidth: 220
        radius: 10
        color: Theme.menuGlass(Theme.menu)
        border.color: Theme.track
    }

    // Used for submenu entries.
    delegate: ActionMenuItem {}
}
