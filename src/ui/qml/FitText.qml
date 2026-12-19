// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic

// Text that may be cut short (elided): pointing at it shows all of it.
Text {
    id: fit
    HoverHandler { id: hover }
    ToolTip.visible: hover.hovered && fit.truncated
    ToolTip.text: fit.text
    ToolTip.delay: 500
}
