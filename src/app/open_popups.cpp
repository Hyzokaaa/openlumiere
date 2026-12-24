// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "open_popups.h"

#include <QQuickItem>
#include <QQuickWindow>

namespace ol {

bool hasOpenPopup(const QQuickWindow *window)
{
    if (!window)
        return false;
    // Open popups live as visible items in the window's overlay layer.
    const auto items = window->contentItem()->childItems();
    for (const QQuickItem *item : items) {
        if (!item->inherits("QQuickOverlay"))
            continue;
        const auto popups = item->childItems();
        for (const QQuickItem *popup : popups) {
            // Tooltips are popups too, but they only show over what the
            // pointer rests on: they take no clicks or wheel turns.
            const QObject *owner = popup->parent();
            if (popup->isVisible() && !(owner && owner->inherits("QQuickToolTip")))
                return true;
        }
    }
    return false;
}

} // namespace ol
