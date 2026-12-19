// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtTest
import OpenLumiere.Ui

Item {
    id: root
    width: 900
    height: 500

    TouchGestures {
        id: gestures
        anchors.fill: parent
        duration: 3600
        position: 600
    }

    SignalSpy { id: toggled; target: gestures; signalName: "controlsToggled" }
    SignalSpy { id: seekBy; target: gestures; signalName: "seekBy" }
    SignalSpy { id: paused; target: gestures; signalName: "pauseToggled" }
    SignalSpy { id: menu; target: gestures; signalName: "menuRequested" }
    SignalSpy { id: seekTo; target: gestures; signalName: "seekTo" }

    TestCase {
        name: "TouchGestures"
        when: windowShown

        function init() {
            for (const spy of [toggled, seekBy, paused, menu, seekTo])
                spy.clear()
            wait(400) // no tap left over from the last test
        }

        function tap(x, y) {
            const t = touchEvent(root)
            t.press(0, root, x, y).commit()
            t.release(0, root, x, y).commit()
        }

        function test_aTapShowsTheControls() {
            tap(450, 250)
            tryCompare(toggled, "count", 1)
            compare(menu.count, 0) // not a right click
            compare(paused.count, 0)
        }

        function test_doubleTapsSeekOrPause() {
            tap(100, 250); tap(100, 250)
            tryCompare(seekBy, "count", 1)
            compare(seekBy.signalArguments[0][0], -10)
            wait(400)
            tap(800, 250); tap(800, 250)
            tryCompare(seekBy, "count", 2)
            compare(seekBy.signalArguments[1][0], 10)
            wait(400)
            tap(450, 250); tap(450, 250)
            tryCompare(paused, "count", 1)
            wait(400)
            compare(toggled.count, 0) // a double tap is not two single ones
        }

        function test_longPressOpensTheMenu() {
            const t = touchEvent(root)
            t.press(0, root, 300, 200).commit()
            wait(900)
            t.release(0, root, 300, 200).commit()
            tryCompare(menu, "count", 1)
            compare(toggled.count, 0)
        }

        function test_slidingMovesThroughTheVideo() {
            const t = touchEvent(root)
            t.press(0, root, 300, 250).commit()
            for (let x = 310; x <= 750; x += 40) {
                t.move(0, root, x, 250).commit()
                wait(10)
            }
            verify(findChild(gestures, "slidePreview").visible)
            t.release(0, root, 750, 250).commit()
            tryCompare(seekTo, "count", 1)
            // 450 px of 900 is half the span (120 s): about a minute on.
            const landed = seekTo.signalArguments[0][0]
            verify(landed > 600 + 50 && landed < 600 + 62, landed)
            compare(toggled.count, 0)
        }
    }
}
