// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "keymap.h"

#include <QEvent>
#include <QObject>
#include <QPointF>

#include <QElapsedTimer>

#include <functional>
#include <optional>

class QEvent;

namespace ol {

class ActionRegistry;

// Window-level event filter: keyboard, wheel and double click → Keymap →
// ActionRegistry. One place for all input instead of scattered QML
// handlers, so every input can be rebound and works the same everywhere.
class InputController final : public QObject
{
    Q_OBJECT

public:
    InputController(const Keymap *keymap, ActionRegistry *actions, QObject *parent = nullptr);

    // Pure translation, exposed for tests.
    static std::optional<InputChord> chordFor(const QEvent *event);

    bool eventFilter(QObject *watched, QEvent *event) override;

    // Wheel events at points where this returns true reach the UI instead
    // (scrolling lists). Position in window coordinates.
    void setWheelPassThrough(std::function<bool(QPointF)> passThrough) { m_wheelPassThrough = std::move(passThrough); }
    // Where mouse shortcuts count (double click, middle click): the video,
    // not buttons. Gets the position and the event type.
    void setClickArea(std::function<bool(QPointF, QEvent::Type)> area) { m_clickArea = std::move(area); }

    // The system's double click time (400 ms without a GUI application).
    static int doubleClickIntervalMs();

    // Capture: the next key (not a lone modifier), wheel notch, double or
    // middle click is reported instead of acted on. Escape cancels.
    void startCapture();
    void cancelCapture();
    bool capturing() const { return m_capturing; }

Q_SIGNALS:
    void captured(const ol::InputChord &chord);
    void captureCancelled();

private:
    const Keymap *m_keymap;
    ActionRegistry *m_actions;
    int m_wheelAccumulator = 0;
    bool m_capturing = false;
    std::function<bool(QPointF)> m_wheelPassThrough;
    std::function<bool(QPointF, QEvent::Type)> m_clickArea;
    // When the last press outside the click area happened: a double click
    // whose first click was there (a menu item, a button) is not the
    // video's, even if its second click lands on the video.
    QElapsedTimer m_clock;
    qint64 m_foreignPressAt = -1;
};

} // namespace ol
