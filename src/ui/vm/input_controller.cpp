// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "input_controller.h"

#include "action_registry.h"

#include <QGuiApplication>
#include <QStyleHints>
#include <QKeyEvent>
#include <QLoggingCategory>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QWheelEvent>

#include <utility>

Q_LOGGING_CATEGORY(lcInput, "ol.input")

namespace ol {

namespace {

// One notch of a classic mouse wheel; touchpads send smaller deltas.
constexpr int kWheelStep = 120;

constexpr Qt::KeyboardModifiers kChordModifiers =
    Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier | Qt::MetaModifier;

// Only Ctrl, Alt, Shift and Meta count (not the keypad, nor AltGr's group
// switch).
Qt::KeyboardModifiers normalized(Qt::KeyboardModifiers mods)
{
    return mods & kChordModifiers;
}

// A symbol needs Shift or AltGr on some layouts and not on others ("+" on a
// US keyboard, "#" on a Spanish one): it counts as the symbol alone, so a
// shortcut works on any layout. Letters, digits and named keys keep Shift.
Qt::KeyboardModifiers forKey(int key, Qt::KeyboardModifiers mods)
{
    const bool letter = key >= Qt::Key_A && key <= Qt::Key_Z;
    const bool digit = key >= Qt::Key_0 && key <= Qt::Key_9;
    const bool symbol = key > Qt::Key_Space && key <= Qt::Key_ydiaeresis && !letter && !digit;
    mods = normalized(mods);
    return symbol ? mods & ~Qt::ShiftModifier : mods;
}

bool isModifierKey(int key)
{
    switch (key) {
    case Qt::Key_Shift:
    case Qt::Key_Control:
    case Qt::Key_Alt:
    case Qt::Key_AltGr:
    case Qt::Key_Meta:
    case Qt::Key_Super_L:
    case Qt::Key_Super_R:
    case Qt::Key_Hyper_L:
    case Qt::Key_Hyper_R:
    case Qt::Key_CapsLock:
    case Qt::Key_NumLock:
    case Qt::Key_unknown:
        return true;
    default:
        return false;
    }
}

} // namespace

InputController::InputController(const Keymap *keymap, ActionRegistry *actions, QObject *parent)
    : QObject(parent)
    , m_keymap(keymap)
    , m_actions(actions)
{
}

std::optional<InputChord> InputController::chordFor(const QEvent *event)
{
    switch (event->type()) {
    case QEvent::KeyPress: {
        const auto *e = static_cast<const QKeyEvent *>(event);
        return InputChord::keyPress(e->key(), forKey(e->key(), e->modifiers()));
    }
    case QEvent::MouseButtonPress: {
        const auto *e = static_cast<const QMouseEvent *>(event);
        if (e->button() != Qt::MiddleButton)
            return std::nullopt;
        return InputChord::of(InputChord::Kind::MiddleClick, normalized(e->modifiers()));
    }
    case QEvent::MouseButtonDblClick: {
        const auto *e = static_cast<const QMouseEvent *>(event);
        if (e->button() != Qt::LeftButton)
            return std::nullopt;
        return InputChord::of(InputChord::Kind::DoubleClick, normalized(e->modifiers()));
    }
    default:
        return std::nullopt;
    }
}

int InputController::doubleClickIntervalMs()
{
    const auto *gui = qobject_cast<const QGuiApplication *>(QCoreApplication::instance());
    return gui ? gui->styleHints()->mouseDoubleClickInterval() : 400;
}

void InputController::startCapture()
{
    m_capturing = true;
    m_wheelAccumulator = 0;
}

void InputController::cancelCapture()
{
    if (!std::exchange(m_capturing, false))
        return;
    Q_EMIT captureCancelled();
}

namespace {

// Mouse events Qt makes up from a touch screen: TouchGestures handles touch
// (a double tap there seeks, it does not also play or pause).
bool fromTouchScreen(const QEvent *event)
{
    if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseButtonDblClick)
        return false;
    const auto *e = static_cast<const QMouseEvent *>(event);
    return e->pointingDevice() && e->pointingDevice()->type() == QInputDevice::DeviceType::TouchScreen;
}

} // namespace

bool InputController::eventFilter(QObject *watched, QEvent *event)
{
    if (fromTouchScreen(event))
        return QObject::eventFilter(watched, event);
    if (m_capturing) {
        std::optional<InputChord> chord;
        switch (event->type()) {
        case QEvent::KeyPress: {
            const auto *e = static_cast<const QKeyEvent *>(event);
            if (e->key() == Qt::Key_Escape && normalized(e->modifiers()) == Qt::NoModifier) {
                cancelCapture();
                return true;
            }
            if (isModifierKey(e->key()) || e->isAutoRepeat())
                return true;
            chord = chordFor(event);
            break;
        }
        case QEvent::KeyRelease:
        case QEvent::ShortcutOverride:
            return true;
        case QEvent::Wheel: {
            const auto *e = static_cast<const QWheelEvent *>(event);
            m_wheelAccumulator += e->angleDelta().y();
            if (std::abs(m_wheelAccumulator) < kWheelStep)
                return true;
            chord = InputChord::of(m_wheelAccumulator > 0 ? InputChord::Kind::WheelUp : InputChord::Kind::WheelDown,
                                   normalized(e->modifiers()));
            break;
        }
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
            chord = chordFor(event); // a single left click still reaches the buttons
            break;
        default:
            break;
        }
        if (!chord)
            return QObject::eventFilter(watched, event);
        m_capturing = false;
        Q_EMIT captured(*chord);
        return true;
    }
    // Typing in a text field (settings search…) is text, not shortcuts.
    if (event->type() == QEvent::KeyPress) {
        const QObject *focus = QGuiApplication::focusObject();
        if (focus && (focus->inherits("QQuickTextInput") || focus->inherits("QQuickTextEdit")))
            return QObject::eventFilter(watched, event);
    }
    // Mouse clicks count on the video (and title bar), not on buttons. A
    // double click counts only when both clicks were there.
    if ((event->type() == QEvent::MouseButtonDblClick || event->type() == QEvent::MouseButtonPress) && m_clickArea) {
        const bool counts = m_clickArea(static_cast<const QMouseEvent *>(event)->position(), event->type());
        if (!m_clock.isValid())
            m_clock.start();
        if (event->type() == QEvent::MouseButtonPress && !counts)
            m_foreignPressAt = m_clock.elapsed();
        const bool firstClickElsewhere = m_foreignPressAt >= 0
            && m_clock.elapsed() - m_foreignPressAt <= doubleClickIntervalMs();
        if (!counts || (event->type() == QEvent::MouseButtonDblClick && firstClickElsewhere))
            return QObject::eventFilter(watched, event);
    }
    std::optional<InputChord> chord;
    if (event->type() == QEvent::Wheel) {
        const auto *e = static_cast<const QWheelEvent *>(event);
        if (m_wheelPassThrough && m_wheelPassThrough(e->position()))
            return QObject::eventFilter(watched, event);
        m_wheelAccumulator += e->angleDelta().y();
        if (std::abs(m_wheelAccumulator) < kWheelStep)
            return true;
        const auto kind = m_wheelAccumulator > 0 ? InputChord::Kind::WheelUp : InputChord::Kind::WheelDown;
        m_wheelAccumulator = 0;
        chord = InputChord::of(kind, normalized(e->modifiers()));
    } else {
        chord = chordFor(event);
    }

    if (!chord)
        return QObject::eventFilter(watched, event);
    const auto binding = m_keymap->lookup(*chord);
    if (!binding)
        return QObject::eventFilter(watched, event);

    if (auto r = m_actions->trigger(binding->actionId, binding->arg); !r && r.error().code != Error::Code::Unsupported)
        qCWarning(lcInput).noquote() << r.error().message;
    return true;
}

} // namespace ol
