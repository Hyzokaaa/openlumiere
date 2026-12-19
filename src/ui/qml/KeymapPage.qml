// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenLumiere.Vm
import "KeyboardLayouts.js" as Layouts

// Options › Keyboard and mouse: a drawn keyboard that shows what each key
// does, and every command with its keys and mouse inputs, to change, add,
// remove or restore. With a search, only the commands that match.
ColumnLayout {
    id: page

    required property KeymapVm keymap
    required property ActionsVm actions
    property string query: ""
    // Only the search results, no keyboard.
    property bool compact: query.length > 0

    // Modifiers of the drawn layer, and a key picked on it.
    property int mods: Qt.NoModifier
    property string picked: ""

    readonly property var keyboard: Layouts.forLocale(Qt, Qt.inputMethod.locale.name)
    readonly property var used: { keymap.revision; return keymap.keyLayer(mods) }
    readonly property string filter: picked.length > 0 ? picked : query
    readonly property var commands: { keymap.revision; return keymap.commands(filter) }

    spacing: 10

    // The input being given to `target`, waiting for an answer when it was
    // in use.
    property var target: null
    property string pendingInput: ""
    property string pendingText: ""

    function add(command) {
        target = command
        pendingInput = ""
        capture.open()
        keymap.startCapture()
    }
    function apply(input) {
        actions.trigger("keymap.bind", { input: input, action: target.action, arg: target.arg })
        capture.close()
    }

    Connections {
        target: page.keymap
        function onCaptured(input, text) {
            const user = page.keymap.usedBy(input)
            if (user.length === 0) {
                page.apply(input)
            } else if (user === page.target.title) {
                capture.close()
            } else {
                // Asks, and still listens: another key tries that one, Escape
                // gives up.
                page.pendingInput = input
                page.pendingText = text
                page.keymap.startCapture()
            }
        }
        function onCapturingChanged() {
            if (!page.keymap.capturing)
                capture.close()
        }
    }

    // The drawn keyboard and its layer.
    RowLayout {
        visible: !page.compact
        Layout.fillWidth: true
        spacing: 6
        Text {
            text: qsTr("Keys with")
            color: Theme.textDim
            font.pixelSize: Theme.smallFontSize
        }
        Repeater {
            model: [
                { m: Qt.NoModifier, t: qsTr("Nothing else") },
                { m: Qt.ControlModifier, t: "Ctrl" },
                { m: Qt.ShiftModifier, t: qsTr("Shift") },
                { m: Qt.AltModifier, t: "Alt" },
                { m: Qt.ControlModifier | Qt.ShiftModifier, t: "Ctrl+" + qsTr("Shift") },
            ]
            delegate: Button {
                id: layerButton
                required property var modelData
                readonly property bool current: page.mods === modelData.m
                objectName: "layer" + modelData.m
                focusPolicy: Qt.NoFocus
                hoverEnabled: true
                text: modelData.t
                onClicked: { page.mods = modelData.m; page.picked = "" }
                background: Rectangle {
                    implicitHeight: 26
                    radius: 6
                    color: layerButton.current ? Theme.accentSoft : (layerButton.hovered ? Theme.hover : Theme.control)
                    border.color: layerButton.current ? Theme.accent : Theme.track
                }
                contentItem: Text {
                    text: layerButton.text
                    color: layerButton.current ? Theme.accent : Theme.text
                    font.pixelSize: Theme.smallFontSize
                    leftPadding: 8
                    rightPadding: 8
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
        Item { Layout.fillWidth: true }
    }

    Item {
        id: board
        objectName: "drawnKeyboard"
        visible: !page.compact
        Layout.fillWidth: true
        // 15 units, half a unit of gap, 3 units of navigation keys.
        readonly property real unit: Math.floor(width / 18.5)
        implicitHeight: unit * 6 + unit * 0.3
        readonly property var bound: page.used

        component KeyCap: Rectangle {
            id: cap
            required property var spec
            readonly property bool isModifier: spec.m !== undefined
            readonly property string what: spec.k ? (board.bound[spec.k] || "") : ""
            readonly property bool active: isModifier ? (page.mods & spec.m) !== 0 : what.length > 0
            width: spec.w * board.unit - 3
            height: board.unit - 3
            radius: 5
            visible: spec.k !== 0 || spec.l.length > 0
            color: active ? Theme.accentSoft : (hover.hovered && (isModifier || what.length > 0) ? Theme.hover : Theme.control)
            border.color: active ? Theme.accent : Theme.track
            Text {
                anchors.centerIn: parent
                width: parent.width - 4
                horizontalAlignment: Text.AlignHCenter
                // Long names shrink to fit their key.
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 7
                text: cap.spec.l
                color: cap.active ? Theme.accent : (cap.isModifier ? Theme.textDim : Theme.textMuted)
                font.pixelSize: cap.spec.l.length > 2 ? 10 : 12
                font.weight: cap.active ? Font.DemiBold : Font.Normal
            }
            HoverHandler { id: hover }
            TapHandler {
                onTapped: {
                    if (cap.isModifier) {
                        page.mods = page.mods ^ cap.spec.m
                        page.picked = ""
                    } else if (cap.what.length > 0) {
                        // Only the command of this key in the list.
                        const text = page.keymap.inputText(page.keymap.keyInput(cap.spec.k, page.mods))
                        page.picked = page.picked === text ? "" : text
                    }
                }
            }
            ToolTip.visible: hover.hovered && what.length > 0
            ToolTip.text: what
            ToolTip.delay: 300
        }

        Column {
            spacing: 0
            Repeater {
                model: page.keyboard.main
                delegate: Row {
                    required property var modelData
                    required property int index
                    height: board.unit + (index === 0 ? board.unit * 0.3 : 0)
                    Repeater {
                        model: parent.modelData
                        delegate: Item {
                            required property var modelData
                            width: modelData.w * board.unit
                            height: board.unit
                            KeyCap { spec: parent.modelData }
                        }
                    }
                }
            }
        }
        Column {
            x: board.unit * 15.5
            Repeater {
                model: page.keyboard.navigation
                delegate: Row {
                    required property var modelData
                    required property int index
                    height: board.unit + (index === 0 ? board.unit * 0.3 : 0)
                    Repeater {
                        model: parent.modelData
                        delegate: Item {
                            required property var modelData
                            width: modelData.w * board.unit
                            height: board.unit
                            KeyCap { spec: parent.modelData }
                        }
                    }
                }
            }
        }
    }

    // Filter and restore everything.
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: page.compact ? 0 : 6
        spacing: 10
        Text {
            Layout.fillWidth: true
            text: page.compact ? qsTr("Keyboard and mouse")
                 : page.picked.length > 0 ? qsTr("What %1 does").arg(page.picked)
                 : qsTr("Click a lit key to see only its command. Mouse inputs are in the list.")
            color: page.compact ? Theme.textMuted : Theme.textDim
            font.pixelSize: page.compact ? 11 : Theme.smallFontSize
            font.weight: page.compact ? Font.DemiBold : Font.Normal
            wrapMode: Text.WordWrap
        }
        Button {
            id: showAll
            visible: page.picked.length > 0
            focusPolicy: Qt.NoFocus
            text: qsTr("Show all")
            onClicked: page.picked = ""
            background: Rectangle { implicitHeight: 28; radius: 6; color: showAll.hovered ? Theme.hover : Theme.control; border.color: Theme.track }
            contentItem: Text { text: showAll.text; color: Theme.text; font.pixelSize: Theme.smallFontSize; leftPadding: 10; rightPadding: 10; verticalAlignment: Text.AlignVCenter }
        }
        Button {
            id: resetAll
            objectName: "resetAllShortcuts"
            visible: !page.compact
            enabled: page.keymap.customized
            focusPolicy: Qt.NoFocus
            text: qsTr("Restore all shortcuts")
            onClicked: page.actions.trigger("keymap.resetAll")
            opacity: enabled ? 1 : 0.45
            background: Rectangle { implicitHeight: 28; radius: 6; color: resetAll.hovered && resetAll.enabled ? Theme.hover : Theme.control; border.color: Theme.track }
            contentItem: Text { text: resetAll.text; color: Theme.text; font.pixelSize: Theme.smallFontSize; leftPadding: 10; rightPadding: 10; verticalAlignment: Text.AlignVCenter }
        }
    }

    // The commands.
    Repeater {
        id: commandList
        objectName: "commandList"
        model: page.commands
        delegate: ColumnLayout {
            id: row
            required property var modelData
            required property int index
            Layout.fillWidth: true
            spacing: 0
            Text {
                visible: row.index === 0 || page.commands[row.index - 1].group !== row.modelData.group
                Layout.topMargin: row.index === 0 ? 4 : 14
                Layout.bottomMargin: 4
                text: row.modelData.groupTitle
                color: Theme.textMuted
                font.pixelSize: 11
                font.weight: Font.DemiBold
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 38
                radius: 6
                color: rowHover.hovered ? Theme.hover : "transparent"
                HoverHandler { id: rowHover }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 4
                    spacing: 6
                    FitText {
                        Layout.fillWidth: true
                        text: row.modelData.title
                        color: Theme.text
                        font.pixelSize: Theme.fontSize
                        elide: Text.ElideRight
                    }
                    Repeater {
                        model: row.modelData.inputs
                        delegate: Rectangle {
                            id: chip
                            required property var modelData
                            implicitWidth: chipRow.implicitWidth + 12
                            implicitHeight: 26
                            radius: 6
                            color: Theme.control
                            border.color: Theme.track
                            HoverHandler { id: chipHover }
                            Row {
                                id: chipRow
                                anchors.centerIn: parent
                                spacing: 4
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: chip.modelData.text
                                    color: Theme.text
                                    font.pixelSize: Theme.smallFontSize
                                }
                                SvgIcon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: chipHover.hovered
                                    path: Icons.close
                                    size: 12
                                    color: Theme.textMuted
                                    TapHandler { onTapped: page.actions.trigger("keymap.unbind", chip.modelData.input) }
                                }
                            }
                            ToolTip.visible: chipHover.hovered
                            ToolTip.text: qsTr("Remove %1").arg(chip.modelData.text)
                            ToolTip.delay: 700
                        }
                    }
                    IconButton {
                        objectName: "addShortcut"
                        implicitWidth: 28
                        implicitHeight: 28
                        iconSize: 14
                        iconPath: Icons.plus
                        tip: qsTr("Add a key or mouse input")
                        onClicked: page.add(row.modelData)
                    }
                    IconButton {
                        implicitWidth: 28
                        implicitHeight: 28
                        iconSize: 14
                        iconPath: Icons.undo
                        opacity: row.modelData.changed ? 1 : 0
                        enabled: row.modelData.changed
                        tip: qsTr("Restore")
                        onClicked: page.actions.trigger("keymap.reset", { action: row.modelData.action, arg: row.modelData.arg })
                    }
                }
            }
        }
    }

    Text {
        visible: page.commands.length === 0 && !page.compact
        text: qsTr("Nothing matches.")
        color: Theme.textMuted
        font.pixelSize: Theme.smallFontSize
    }

    // Waiting for the new input; asks before taking one in use.
    Popup {
        id: capture
        objectName: "capturePopup"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 380
        modal: true
        closePolicy: Popup.NoAutoClose
        padding: 20
        onClosed: {
            page.pendingInput = ""
            if (page.keymap.capturing)
                page.keymap.cancelCapture()
        }
        Overlay.modal: Rectangle { color: "#66000000" }
        background: Rectangle { radius: 12; color: Theme.panel; border.color: Theme.track }

        contentItem: ColumnLayout {
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: page.target ? page.target.title : ""
                color: Theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                visible: page.pendingInput.length === 0
                text: qsTr("Press a key or a combination. The mouse works too: turn the wheel, double click or middle click. Escape cancels.")
                color: Theme.textDim
                font.pixelSize: Theme.smallFontSize
                wrapMode: Text.WordWrap
            }
            Text {
                objectName: "captureConflict"
                Layout.fillWidth: true
                visible: page.pendingInput.length > 0
                text: qsTr("%1 already does “%2”. Use it here instead, or press another key.").arg(page.pendingText).arg(page.keymap.usedBy(page.pendingInput))
                color: Theme.text
                font.pixelSize: Theme.smallFontSize
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                Button {
                    id: cancelCapture
                    focusPolicy: Qt.NoFocus
                    text: qsTr("Cancel")
                    onClicked: capture.close()
                    background: Rectangle { implicitHeight: 30; radius: 6; color: cancelCapture.hovered ? Theme.hover : Theme.control; border.color: Theme.track }
                    contentItem: Text { text: cancelCapture.text; color: Theme.text; font.pixelSize: Theme.smallFontSize; leftPadding: 12; rightPadding: 12; verticalAlignment: Text.AlignVCenter }
                }
                Button {
                    id: replace
                    objectName: "replaceShortcut"
                    visible: page.pendingInput.length > 0
                    focusPolicy: Qt.NoFocus
                    text: qsTr("Use it here")
                    onClicked: page.apply(page.pendingInput)
                    background: Rectangle { implicitHeight: 30; radius: 6; color: replace.hovered ? Qt.lighter(Theme.accent, 1.1) : Theme.accent }
                    contentItem: Text { text: replace.text; color: Theme.textOnAccent; font.pixelSize: Theme.smallFontSize; font.weight: Font.DemiBold; leftPadding: 12; rightPadding: 12; verticalAlignment: Text.AlignVCenter }
                }
            }
        }
    }
}
