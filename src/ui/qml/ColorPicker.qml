// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Any colour: saturation and brightness in the square, hue in the bar
// below, or its #rrggbb. `picked` fires while it changes, so what it
// colours follows at once.
Popup {
    id: picker

    property color value: "#2dd4bf"
    signal picked(string hex)

    property real hue: 0
    property real sat: 1
    property real val: 1
    // Set from `value` when it opens; afterwards the controls drive it.
    function load(c) {
        const col = Qt.color(c)
        hue = col.hsvHue < 0 ? hue : col.hsvHue
        sat = col.hsvSaturation
        val = col.hsvValue
        hex.text = col.toString()
    }
    function emitColour() {
        const c = Qt.hsva(hue, sat, val, 1)
        hex.text = c.toString()
        picked(c.toString())
    }
    onAboutToShow: load(value)

    modal: false
    padding: 14
    background: Rectangle {
        radius: 10
        color: Theme.menu
        border.color: Theme.track
    }

    contentItem: ColumnLayout {
        spacing: 10

        // Saturation (across) and brightness (down) of the hue.
        Rectangle {
            id: square
            objectName: "colorSquare"
            Layout.preferredWidth: 220
            Layout.preferredHeight: 150
            radius: 6
            color: Qt.hsva(picker.hue, 1, 1, 1)
            Rectangle {
                anchors.fill: parent
                radius: 6
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "white" }
                    GradientStop { position: 1; color: "#00ffffff" }
                }
            }
            Rectangle {
                anchors.fill: parent
                radius: 6
                gradient: Gradient {
                    GradientStop { position: 0; color: "#00000000" }
                    GradientStop { position: 1; color: "black" }
                }
            }
            Rectangle {
                x: picker.sat * square.width - width / 2
                y: (1 - picker.val) * square.height - height / 2
                width: 14
                height: 14
                radius: 7
                color: "transparent"
                border.width: 2
                border.color: picker.val > 0.5 ? "black" : "white"
            }
            MouseArea {
                anchors.fill: parent
                preventStealing: true
                function pick(mouse) {
                    picker.sat = Math.max(0, Math.min(1, mouse.x / width))
                    picker.val = Math.max(0, Math.min(1, 1 - mouse.y / height))
                    picker.emitColour()
                }
                onPressed: mouse => pick(mouse)
                onPositionChanged: mouse => pick(mouse)
            }
        }

        // Hue.
        Rectangle {
            id: hueBar
            objectName: "hueBar"
            Layout.preferredWidth: 220
            Layout.preferredHeight: 14
            radius: 7
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.000; color: "#ff0000" }
                GradientStop { position: 0.167; color: "#ffff00" }
                GradientStop { position: 0.333; color: "#00ff00" }
                GradientStop { position: 0.500; color: "#00ffff" }
                GradientStop { position: 0.667; color: "#0000ff" }
                GradientStop { position: 0.833; color: "#ff00ff" }
                GradientStop { position: 1.000; color: "#ff0000" }
            }
            Rectangle {
                x: picker.hue * hueBar.width - width / 2
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                radius: 8
                color: Qt.hsva(picker.hue, 1, 1, 1)
                border.width: 2
                border.color: "white"
            }
            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                preventStealing: true
                function pick(mouse) {
                    picker.hue = Math.max(0, Math.min(0.999, (mouse.x - 6) / hueBar.width))
                    picker.emitColour()
                }
                onPressed: mouse => pick(mouse)
                onPositionChanged: mouse => pick(mouse)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Rectangle {
                width: 30
                height: 30
                radius: 15
                color: Qt.hsva(picker.hue, picker.sat, picker.val, 1)
                border.color: Theme.track
            }
            TextField {
                id: hex
                objectName: "hexField"
                Layout.fillWidth: true
                color: Theme.text
                font.family: "monospace"
                font.pixelSize: Theme.fontSize
                maximumLength: 7
                validator: RegularExpressionValidator { regularExpression: /#?[0-9a-fA-F]{0,6}/ }
                background: Rectangle {
                    implicitHeight: 30
                    radius: 6
                    color: Theme.control
                    border.color: hex.activeFocus ? Theme.accent : Theme.track
                }
                onTextEdited: {
                    const t = text.startsWith("#") ? text : "#" + text
                    if (/^#[0-9a-fA-F]{6}$/.test(t)) {
                        picker.load(t)
                        picker.picked(Qt.color(t).toString())
                    }
                }
            }
            Button {
                objectName: "pickerDone"
                text: qsTr("Done")
                focusPolicy: Qt.NoFocus
                onClicked: picker.close()
                background: Rectangle {
                    implicitHeight: 30
                    radius: 8
                    color: Theme.accent
                }
                contentItem: Text {
                    text: parent.text
                    color: Theme.textOnAccent
                    font.pixelSize: Theme.fontSize
                    font.weight: Font.DemiBold
                    leftPadding: 10
                    rightPadding: 10
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
