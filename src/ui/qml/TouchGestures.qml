// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import "Format.js" as Format

// Touch screens on the video: a tap shows or hides the controls; a double
// tap goes back 10 s on the left third, forward on the right, and plays or
// pauses in the middle; a long press opens the menu; sliding sideways moves
// through the video (the width is two minutes), showing where it lands.
// Mouse and touchpad input is not this item's: it ignores them.
Item {
    id: gestures

    property real duration: 0
    property real position: 0
    // Seconds the whole width moves by (less on a short video).
    readonly property real span: Math.min(duration, 120)

    signal controlsToggled()
    signal seekBy(real seconds)
    signal pauseToggled()
    signal menuRequested(point at)
    signal seekTo(real seconds)

    // Where a slide would land; -1 while not sliding.
    property real target: -1
    property real startPosition: 0

    TapHandler {
        id: taps
        acceptedDevices: PointerDevice.TouchScreen
        longPressThreshold: 0.6
        onTapped: (point, button) => {
            if (tapCount >= 2) {
                single.stop()
                const x = point.position.x
                if (x < gestures.width / 3)
                    gestures.seekBy(-10)
                else if (x > gestures.width * 2 / 3)
                    gestures.seekBy(10)
                else
                    gestures.pauseToggled()
            } else {
                single.restart()
            }
        }
        onLongPressed: {
            single.stop()
            gestures.menuRequested(point.position)
        }
    }
    // A single tap waits a moment: it may be the first of two.
    Timer {
        id: single
        interval: 250
        onTriggered: gestures.controlsToggled()
    }

    DragHandler {
        id: slide
        acceptedDevices: PointerDevice.TouchScreen
        target: null
        yAxis.enabled: false
        enabled: gestures.duration > 0
        onActiveChanged: {
            if (active) {
                single.stop()
                gestures.startPosition = gestures.position
            } else if (gestures.target >= 0) {
                gestures.seekTo(gestures.target)
                gestures.target = -1
            }
        }
        onTranslationChanged: {
            if (active && gestures.width > 0)
                gestures.target = Math.max(0, Math.min(gestures.duration,
                    gestures.startPosition + translation.x / gestures.width * gestures.span))
        }
    }

    // Where the slide lands, and how far.
    Rectangle {
        objectName: "slidePreview"
        visible: gestures.target >= 0
        anchors.centerIn: parent
        width: slideText.implicitWidth + 32
        height: slideText.implicitHeight + 16
        radius: 10
        color: "#cc000000"
        Text {
            id: slideText
            anchors.centerIn: parent
            readonly property real delta: gestures.target - gestures.startPosition
            text: Format.time(gestures.target) + "  (" + (delta < 0 ? "−" : "+") + Format.time(Math.abs(delta)) + ")"
            color: Theme.text
            font.pixelSize: 20
            font.weight: Font.DemiBold
            font.features: { "tnum": 1 }
        }
    }
}
