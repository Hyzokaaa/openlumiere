// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenLumiere.Vm

// Options, generated from the settings schema: categories on the left, a
// search that works in any language, one control per kind of setting.
Popup {
    id: dialog

    required property SettingsVm settings
    required property ActionsVm actions
    // For the Updates category: the version and a check button.
    property UpdatesVm updates: null
    // For Keyboard and mouse, and for searches.
    property KeymapVm keymap: null
    readonly property int keymapMatches: keymap && query.length > 0 ? (keymap.revision, keymap.commands(query).length) : 0

    // Up to this many choices show as buttons; more, as a drop-down list.
    readonly property int maxButtons: 6
    property string category: settings.categories.length > 0 ? settings.categories[0].id : ""
    readonly property string query: search.text.trim()
    // Rebuilt for another category, search or language, not for a value:
    // each row reads its own value (rebuilding would jump to the top).
    readonly property var items: {
        settings.language
        const all = settings.settings(query, category)
        // On a Flatpak the channel is shown with the version, as a switch of its own.
        return updates && updates.channelFixed ? all.filter(s => s.key !== "updates.experimental") : all
    }

    readonly property string updateStatus: {
        if (!updates)
            return ""
        if (updates.checking)
            return qsTr("Checking for updates…")
        const at = updates.lastChecked
        const last = isNaN(at) ? qsTr("Never checked")
                               : qsTr("Last checked: %1").arg(at.toLocaleString(Qt.locale(), Locale.ShortFormat))
        if (updates.available)
            return qsTr("Version %1 is available").arg(updates.version) + "\n" + last
        if (updates.checkFailed)
            return qsTr("Could not check for updates") + "\n" + last
        return last
    }

    readonly property string categoryTitle: {
        settings.language
        const c = settings.categories.find(c => c.id === category)
        return c ? c.title : ""
    }

    modal: true
    focus: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(900, parent ? parent.width - 48 : 900)
    height: Math.min(640, parent ? parent.height - 48 : 640)
    padding: 0
    onOpened: search.forceActiveFocus()
    onClosed: search.text = ""

    Overlay.modal: Rectangle { color: "#99000000" }

    background: Rectangle {
        radius: 14
        color: Theme.panel
        border.color: Theme.track
    }

    component Pill: Button {
        id: pill
        property bool selected: false
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        background: Rectangle {
            implicitHeight: 32
            radius: 8
            color: pill.selected ? Theme.accentSoft : (pill.hovered ? Theme.hover : Theme.control)
            border.color: pill.selected ? Theme.accent : Theme.track
        }
        contentItem: Text {
            text: pill.text
            color: pill.selected ? Theme.accent : Theme.text
            font.pixelSize: Theme.fontSize
            font.weight: pill.selected ? Font.DemiBold : Font.Normal
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            leftPadding: 12
            rightPadding: 12
        }
    }

    contentItem: ColumnLayout {
        spacing: 0

        // Title, search, close.
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            Layout.bottomMargin: 12
            spacing: 12
            Text {
                text: qsTr("Options")
                color: Theme.text
                font.pixelSize: 18
                font.weight: Font.DemiBold
            }
            TextField {
                id: search
                objectName: "settingsSearch"
                Layout.fillWidth: true
                placeholderText: qsTr("Search options")
                placeholderTextColor: Theme.textMuted
                color: Theme.text
                font.pixelSize: Theme.fontSize
                leftPadding: 34
                background: Rectangle {
                    implicitHeight: 36
                    radius: 8
                    color: Theme.control
                    border.color: search.activeFocus ? Theme.accent : Theme.track
                    SvgIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        x: 10
                        path: "M11 5a6 6 0 1 0 0 12a6 6 0 1 0 0 -12z M20 20l-4.5 -4.5"
                        size: 16
                        color: Theme.textMuted
                    }
                }
                Keys.onEscapePressed: if (text.length > 0) text = ""; else dialog.close()
            }
            IconButton {
                tip: qsTr("Close")
                iconPath: Icons.close
                iconSize: 18
                onClicked: dialog.close()
            }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Categories.
            ColumnLayout {
                // Fixed width: its buttons fill it, it does not fill the row.
                Layout.fillWidth: false
                Layout.preferredWidth: 190
                Layout.maximumWidth: 190
                Layout.fillHeight: true
                Layout.topMargin: 10
                spacing: 2
                Repeater {
                    model: dialog.settings.categories
                    delegate: Button {
                        id: cat
                        required property var modelData
                        readonly property bool current: dialog.query.length === 0 && dialog.category === modelData.id
                        Layout.fillWidth: true
                        Layout.leftMargin: 8
                        Layout.rightMargin: 8
                        focusPolicy: Qt.NoFocus
                        hoverEnabled: true
                        text: modelData.title
                        onClicked: { search.text = ""; dialog.category = modelData.id }
                        background: Rectangle {
                            implicitHeight: 36
                            radius: 8
                            color: cat.current ? Theme.accentSoft : (cat.hovered ? Theme.hover : "transparent")
                        }
                        contentItem: Text {
                            text: cat.text
                            color: cat.current ? Theme.accent : Theme.text
                            font.pixelSize: Theme.fontSize
                            font.weight: cat.current ? Font.DemiBold : Font.Normal
                            verticalAlignment: Text.AlignVCenter
                            leftPadding: 12
                        }
                    }
                }
                Item { Layout.fillHeight: true }
                // Everything back as it came.
                Button {
                    id: restoreAll
                    objectName: "restoreAllSettings"
                    Layout.fillWidth: true
                    Layout.margins: 8
                    Layout.bottomMargin: 14
                    focusPolicy: Qt.NoFocus
                    hoverEnabled: true
                    enabled: (dialog.settings.revision, dialog.settings.customized(""))
                    text: qsTr("Restore all")
                    onClicked: confirmRestore.ask("")
                    background: Rectangle {
                        implicitHeight: 32
                        radius: 8
                        color: restoreAll.hovered && restoreAll.enabled ? Theme.hover : "transparent"
                        border.color: Theme.track
                    }
                    contentItem: Text {
                        text: restoreAll.text
                        color: restoreAll.enabled ? Theme.textDim : Theme.textMuted
                        opacity: restoreAll.enabled ? 1 : 0.6
                        font.pixelSize: Theme.smallFontSize
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
            Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: Theme.line }

            // Settings of the category, or search results.
            // The preview stays in sight while its settings scroll.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0
                // This section back to its defaults.
                RowLayout {
                    visible: dialog.query.length === 0
                    Layout.fillWidth: true
                    Layout.leftMargin: 20
                    Layout.rightMargin: 16
                    Layout.topMargin: 12
                    FitText {
                        Layout.fillWidth: true
                        text: dialog.categoryTitle
                        color: Theme.text
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Button {
                        id: restoreSection
                        objectName: "restoreSection"
                        focusPolicy: Qt.NoFocus
                        hoverEnabled: true
                        enabled: (dialog.settings.revision, dialog.settings.customized(dialog.category))
                        text: qsTr("Restore defaults")
                        onClicked: confirmRestore.ask(dialog.category)
                        opacity: enabled ? 1 : 0.45
                        background: Rectangle {
                            implicitHeight: 28
                            radius: 6
                            color: restoreSection.hovered && restoreSection.enabled ? Theme.hover : Theme.control
                            border.color: Theme.track
                        }
                        contentItem: Text {
                            text: restoreSection.text
                            color: Theme.text
                            font.pixelSize: Theme.smallFontSize
                            leftPadding: 10
                            rightPadding: 10
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
                SubtitlePreview {
                    objectName: "subtitlePreview"
                    visible: dialog.category === "subtitleStyle" && dialog.query.length === 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: height
                    Layout.margins: 16
                    Layout.bottomMargin: 8
                    settings: dialog.settings
                }
                ListView {
                    id: list
                    objectName: "settingsList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: dialog.items
                    spacing: 0
                    topMargin: 6
                    bottomMargin: 12

                    // Updates: which version this is, when it last looked for a
                    // newer one, and a check right now. The answer shows here:
                    // the usual prompt and messages are beneath this dialog.
                    // Explicit heights, not a Column: a footer that takes its
                    // size a frame late leaves its buttons out of reach.
                    footer: Item {
                        width: list.width
                        height: updatesRow.height + (keymapLoader.shown ? keymapLoader.height + 16 : 0)
                        Item {
                            id: updatesRow
                            objectName: "updatesRow"
                            readonly property bool shown: dialog.updates !== null && dialog.category === "updates"
                                                          && dialog.query.length === 0
                            width: parent.width
                            height: shown ? checkRow.implicitHeight + channelRow.height + 28 : 0
                            visible: shown
                            // A Flatpak: OpenLumière Experimental is an app of its own,
                            // installed next to this one by the system's installer.
                            ColumnLayout {
                                id: channelRow
                                objectName: "channelRow"
                                // "Install…" shows the ways to install it.
                                property bool installing: false
                                visible: dialog.updates !== null && dialog.updates.channelFixed
                                anchors { left: parent.left; right: parent.right; top: parent.top }
                                anchors { topMargin: 14; leftMargin: 20; rightMargin: 20 }
                                height: visible ? implicitHeight + 16 : 0
                                spacing: 3
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 16
                                    Text {
                                        Layout.fillWidth: true
                                        text: dialog.updates && dialog.updates.experimental
                                              ? qsTr("You are using OpenLumière Experimental") : qsTr("Experimental version")
                                        color: Theme.text
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        wrapMode: Text.WordWrap
                                    }
                                    Pill {
                                        objectName: "installExperimentalButton"
                                        visible: dialog.updates !== null && !dialog.updates.experimental
                                        text: qsTr("Install…")
                                        selected: channelRow.installing
                                        onClicked: channelRow.installing = !channelRow.installing
                                    }
                                }
                                Text {
                                    objectName: "channelText"
                                    Layout.fillWidth: true
                                    text: !dialog.updates ? ""
                                        : dialog.updates.experimental
                                          ? qsTr("It updates to every test build and may have bugs. The regular version is an app of its own: to go back, open “OpenLumière”. You can uninstall this one from your software centre whenever you like.")
                                          : qsTr("An app of its own, installed next to this one, with its own icon. It gets every test build and may have bugs. It starts with your settings.")
                                    color: Theme.textDim
                                    font.pixelSize: Theme.smallFontSize
                                    wrapMode: Text.WordWrap
                                }
                                ExperimentalInstall {
                                    objectName: "experimentalInstall"
                                    visible: channelRow.installing && dialog.updates !== null && !dialog.updates.experimental
                                    Layout.fillWidth: true
                                    Layout.topMargin: 10
                                    updates: dialog.updates
                                    actions: dialog.actions
                                }
                            }
                            RowLayout {
                                id: checkRow
                                anchors { left: parent.left; right: parent.right; top: channelRow.bottom }
                                anchors { topMargin: 20; leftMargin: 20; rightMargin: 20 }
                                spacing: 16
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3
                                    Text {
                                        Layout.fillWidth: true
                                        text: dialog.updates ? qsTr("You have version %1").arg(dialog.updates.currentVersion) : ""
                                        color: Theme.text
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        wrapMode: Text.WordWrap
                                    }
                                    Text {
                                        objectName: "checkUpdatesStatus"
                                        Layout.fillWidth: true
                                        text: dialog.updateStatus
                                        color: dialog.updates && dialog.updates.available ? Theme.accent : Theme.textDim
                                        font.pixelSize: Theme.smallFontSize
                                        wrapMode: Text.WordWrap
                                    }
                                }
                                Pill {
                                    readonly property string actionId: dialog.updates && dialog.updates.available
                                                                     ? "updates.show" : "updates.check"
                                    objectName: "checkUpdatesButton"
                                    selected: actionId === "updates.show"
                                    text: (dialog.actions.language, dialog.actions.title(actionId))
                                    enabled: dialog.updates !== null && !dialog.updates.checking
                                    opacity: enabled ? 1 : 0.5
                                    onClicked: {
                                        if (actionId === "updates.show")
                                            dialog.close()
                                        dialog.actions.trigger(actionId)
                                    }
                                }
                            }
                        }

                        // Keyboard and mouse: the keymap page; with a search,
                        // the commands that match.
                        Loader {
                            id: keymapLoader
                            readonly property bool shown: dialog.keymap !== null
                                && (dialog.query.length > 0 ? dialog.keymapMatches > 0 : dialog.category === "keyboard")
                            x: 20
                            y: updatesRow.height
                            width: parent.width - 40
                            height: item ? item.implicitHeight : 0
                            active: shown
                            visible: shown
                            sourceComponent: KeymapPage {
                                keymap: dialog.keymap
                                actions: dialog.actions
                                query: dialog.query
                            }
                        }
                    }

                    delegate: ColumnLayout {
                        id: row
                        required property var modelData
                        readonly property var value: { dialog.settings.revision; return dialog.settings.value(modelData.key) }
                        width: ListView.view.width
                        spacing: 6

                        Item { implicitHeight: 8 }
                        Text {
                            visible: dialog.query.length > 0
                            Layout.leftMargin: 20
                            text: row.modelData.categoryTitle
                            color: Theme.textMuted
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.capitalization: Font.AllUppercase
                            font.letterSpacing: 0.5
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            Layout.rightMargin: 20
                            spacing: 16
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                Text {
                                    Layout.fillWidth: true
                                    text: row.modelData.title
                                    color: Theme.text
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    wrapMode: Text.WordWrap
                                }
                                Text {
                                    Layout.fillWidth: true
                                    visible: text.length > 0
                                    text: row.modelData.description
                                    color: Theme.textDim
                                    font.pixelSize: Theme.smallFontSize
                                    wrapMode: Text.WordWrap
                                }
                            }
                            Switch {
                                id: toggle
                                visible: row.modelData.kind === "bool"
                                checked: row.value === true
                                focusPolicy: Qt.NoFocus
                                onToggled: dialog.actions.trigger("settings.set", { key: row.modelData.key, value: checked })
                                indicator: Rectangle {
                                    implicitWidth: 40
                                    implicitHeight: 22
                                    radius: 11
                                    color: toggle.checked ? Theme.accent : Theme.track
                                    Rectangle {
                                        x: toggle.checked ? parent.width - width - 3 : 3
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 16
                                        height: 16
                                        radius: 8
                                        color: "white"
                                        Behavior on x { NumberAnimation { duration: 120 } }
                                    }
                                }
                            }
                        }
                        // Many choices (languages): a drop-down list.
                        ComboBox {
                            id: combo
                            objectName: "choiceList"
                            readonly property var choices: row.modelData.choices || []
                            visible: row.modelData.kind === "choice" && choices.length > dialog.maxButtons && row.modelData.widget !== "color"
                            Layout.leftMargin: 20
                            Layout.preferredWidth: 280
                            implicitHeight: 34
                            focusPolicy: Qt.NoFocus
                            hoverEnabled: true
                            model: visible ? choices : []
                            textRole: "title"
                            valueRole: "value"
                            currentIndex: choices.findIndex(c => c.value === row.value)
                            onActivated: index => dialog.actions.trigger("settings.set",
                                                                         { key: row.modelData.key, value: choices[index].value })
                            background: Rectangle {
                                radius: 8
                                color: combo.hovered ? Theme.hover : Theme.control
                                border.color: combo.popup.visible ? Theme.accent : Theme.track
                            }
                            contentItem: Text {
                                leftPadding: 12
                                rightPadding: 32
                                text: combo.displayText
                                color: Theme.text
                                font.pixelSize: Theme.fontSize
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                            }
                            indicator: SvgIcon {
                                x: combo.width - width - 10
                                anchors.verticalCenter: parent.verticalCenter
                                path: "M7 10l5 5 5 -5"
                                size: 16
                                color: Theme.textDim
                            }
                            delegate: ItemDelegate {
                                id: option
                                required property var modelData
                                required property int index
                                width: ListView.view ? ListView.view.width : implicitWidth
                                implicitHeight: 32
                                hoverEnabled: true
                                highlighted: combo.highlightedIndex === index
                                contentItem: Text {
                                    leftPadding: 6
                                    text: option.modelData.title
                                    color: option.index === combo.currentIndex ? Theme.accent : Theme.text
                                    font.pixelSize: Theme.fontSize
                                    font.weight: option.index === combo.currentIndex ? Font.DemiBold : Font.Normal
                                    verticalAlignment: Text.AlignVCenter
                                }
                                background: Rectangle {
                                    radius: 6
                                    color: option.highlighted || option.hovered ? Theme.hover : "transparent"
                                }
                            }
                            popup: Popup {
                                y: combo.height + 4
                                width: combo.width
                                height: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, 320)
                                padding: 6
                                contentItem: ListView {
                                    clip: true
                                    implicitHeight: contentHeight
                                    model: combo.popup.visible ? combo.delegateModel : null
                                    currentIndex: combo.highlightedIndex
                                    ScrollIndicator.vertical: ScrollIndicator {}
                                }
                                background: Rectangle {
                                    radius: 10
                                    color: Theme.menu
                                    border.color: Theme.track
                                }
                            }
                        }
                        // Colours: swatches. "system" is the desktop's accent, ""
                        // is none; with anyColor, the last one opens a picker
                        // and shows the user's own colour once chosen.
                        Row {
                            id: swatches
                            objectName: "colorSwatches"
                            visible: row.modelData.widget === "color"
                            Layout.leftMargin: 20
                            spacing: 10
                            readonly property bool own: row.modelData.anyColor === true
                                && row.modelData.choices.every(c => c.value !== row.value)
                            function set(value) {
                                dialog.actions.trigger("settings.set", { key: row.modelData.key, value: value })
                            }
                            Repeater {
                                model: row.modelData.widget === "color" ? row.modelData.choices : []
                                delegate: Rectangle {
                                    id: swatch
                                    required property var modelData
                                    objectName: "swatch_" + (modelData.value.length > 0 ? modelData.value : "none")
                                    readonly property bool current: row.value === modelData.value
                                    width: 30
                                    height: 30
                                    radius: 15
                                    color: modelData.value === "system" ? Theme.system.accent
                                         : modelData.value.length === 0 ? Theme.basePalette.window
                                         : modelData.value
                                    border.width: current ? 3 : 1
                                    border.color: current ? Theme.text : Theme.track
                                    Accessible.role: Accessible.RadioButton
                                    Accessible.name: modelData.title
                                    // The system's: an "A" for automatic.
                                    Text {
                                        visible: swatch.modelData.value === "system"
                                        anchors.centerIn: parent
                                        text: "A"
                                        color: Theme.luminance(swatch.color) > 0.18 ? "#0b0c0f" : "white"
                                        font.pixelSize: 13
                                        font.weight: Font.Bold
                                    }
                                    // None: struck through.
                                    Rectangle {
                                        visible: swatch.modelData.value.length === 0
                                        anchors.centerIn: parent
                                        width: parent.width - 8
                                        height: 2
                                        rotation: -45
                                        color: Theme.textMuted
                                    }
                                    HoverHandler { id: swatchHover; cursorShape: Qt.PointingHandCursor }
                                    TapHandler { onTapped: swatches.set(swatch.modelData.value) }
                                    ToolTip.visible: swatchHover.hovered
                                    ToolTip.text: modelData.title
                                    ToolTip.delay: 400
                                }
                            }
                            // The user's own colour.
                            Rectangle {
                                id: ownSwatch
                                objectName: "swatch_own"
                                visible: row.modelData.anyColor === true
                                width: 30
                                height: 30
                                radius: 15
                                border.width: swatches.own ? 3 : 0
                                border.color: Theme.text
                                color: swatches.own ? row.value : "transparent"
                                gradient: swatches.own ? null : rainbow
                                Gradient {
                                    id: rainbow
                                    orientation: Gradient.Horizontal
                                    GradientStop { position: 0.0; color: "#ff5f5f" }
                                    GradientStop { position: 0.33; color: "#ffd45f" }
                                    GradientStop { position: 0.66; color: "#5fd4ff" }
                                    GradientStop { position: 1.0; color: "#c85fff" }
                                }
                                Text {
                                    visible: !swatches.own
                                    anchors.centerIn: parent
                                    text: "+"
                                    color: "#0b0c0f"
                                    font.pixelSize: 18
                                    font.weight: Font.Bold
                                }
                                Accessible.role: Accessible.Button
                                Accessible.name: qsTr("Your own colour")
                                HoverHandler { id: ownHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler { onTapped: ownPicker.open() }
                                ToolTip.visible: ownHover.hovered
                                ToolTip.text: qsTr("Your own colour")
                                ToolTip.delay: 400
                                ColorPicker {
                                    id: ownPicker
                                    objectName: "colorPicker"
                                    y: ownSwatch.height + 6
                                    value: swatches.own ? row.value
                                         : row.value === "system" ? Theme.system.accent
                                         : row.value.length > 0 ? row.value : "#3f6fd8"
                                    onPicked: hex => swatches.set(hex)
                                }
                            }
                        }
                        // Numbers: a slider with the value beside it. Moving it
                        // applies at once (subtitles change on the video too).
                        RowLayout {
                            visible: row.modelData.kind === "number"
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            Layout.rightMargin: 20
                            spacing: 12
                            Slider {
                                id: slider
                                objectName: "numberSlider"
                                Layout.fillWidth: true
                                focusPolicy: Qt.NoFocus
                                from: row.modelData.minimum !== undefined ? row.modelData.minimum : 0
                                to: row.modelData.maximum !== undefined ? row.modelData.maximum : 100
                                stepSize: row.modelData.step || 1
                                snapMode: Slider.SnapAlways
                                value: row.modelData.kind === "number" ? row.value : 0
                                onMoved: dialog.actions.trigger("settings.set", { key: row.modelData.key, value: value })
                                background: Rectangle {
                                    x: slider.leftPadding
                                    y: slider.topPadding + slider.availableHeight / 2 - height / 2
                                    width: slider.availableWidth
                                    height: 4
                                    radius: 2
                                    color: Theme.track
                                    Rectangle {
                                        width: slider.visualPosition * parent.width
                                        height: parent.height
                                        radius: 2
                                        color: Theme.accent
                                    }
                                }
                                handle: Rectangle {
                                    x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
                                    y: slider.topPadding + slider.availableHeight / 2 - height / 2
                                    width: 16
                                    height: 16
                                    radius: 8
                                    color: slider.pressed ? Theme.accent : "white"
                                }
                            }
                            Text {
                                Layout.preferredWidth: 52
                                horizontalAlignment: Text.AlignRight
                                text: Math.round(slider.value) + (row.modelData.unit ? " " + row.modelData.unit : "")
                                color: Theme.text
                                font.pixelSize: Theme.fontSize
                                font.features: { "tnum": 1 }
                            }
                        }
                        // Fonts: the system's, and the default.
                        ComboBox {
                            id: fontList
                            objectName: "fontList"
                            visible: row.modelData.widget === "font"
                            Layout.leftMargin: 20
                            Layout.preferredWidth: 280
                            implicitHeight: 34
                            focusPolicy: Qt.NoFocus
                            hoverEnabled: true
                            readonly property var fonts: visible ? [""].concat(Qt.fontFamilies()) : []
                            model: fonts
                            currentIndex: Math.max(0, fonts.indexOf(row.value))
                            displayText: currentIndex <= 0 ? qsTr("Default") : fonts[currentIndex]
                            onActivated: index => dialog.actions.trigger("settings.set", { key: row.modelData.key, value: fonts[index] })
                            background: Rectangle {
                                radius: 8
                                color: fontList.hovered ? Theme.hover : Theme.control
                                border.color: fontList.popup.visible ? Theme.accent : Theme.track
                            }
                            contentItem: Text {
                                leftPadding: 12
                                rightPadding: 32
                                text: fontList.displayText
                                font.family: fontList.currentIndex > 0 ? fontList.fonts[fontList.currentIndex] : Qt.application.font.family
                                color: Theme.text
                                font.pixelSize: Theme.fontSize
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                            }
                            indicator: SvgIcon {
                                x: fontList.width - width - 10
                                anchors.verticalCenter: parent.verticalCenter
                                path: "M7 10l5 5 5 -5"
                                size: 16
                                color: Theme.textDim
                            }
                            delegate: ItemDelegate {
                                id: fontOption
                                required property var modelData
                                required property int index
                                width: ListView.view ? ListView.view.width : implicitWidth
                                implicitHeight: 32
                                hoverEnabled: true
                                highlighted: fontList.highlightedIndex === index
                                contentItem: Text {
                                    leftPadding: 6
                                    text: fontOption.index === 0 ? qsTr("Default") : fontOption.modelData
                                    font.family: fontOption.index === 0 ? Qt.application.font.family : fontOption.modelData
                                    color: fontOption.index === fontList.currentIndex ? Theme.accent : Theme.text
                                    font.pixelSize: Theme.fontSize
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                }
                                background: Rectangle {
                                    radius: 6
                                    color: fontOption.highlighted || fontOption.hovered ? Theme.hover : "transparent"
                                }
                            }
                            popup: Popup {
                                y: fontList.height + 4
                                width: fontList.width
                                height: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, 320)
                                padding: 6
                                contentItem: ListView {
                                    clip: true
                                    implicitHeight: contentHeight
                                    model: fontList.popup.visible ? fontList.delegateModel : null
                                    currentIndex: fontList.highlightedIndex
                                    ScrollIndicator.vertical: ScrollIndicator {}
                                }
                                background: Rectangle {
                                    radius: 10
                                    color: Theme.menu
                                    border.color: Theme.track
                                }
                            }
                        }
                        Flow {
                            visible: row.modelData.kind === "choice" && !combo.visible && row.modelData.widget !== "color"
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            Layout.rightMargin: 20
                            spacing: 8
                            Repeater {
                                model: row.modelData.choices
                                delegate: Pill {
                                    required property var modelData
                                    text: modelData.title
                                    selected: row.value === modelData.value
                                    onClicked: dialog.actions.trigger("settings.set", { key: row.modelData.key, value: modelData.value })
                                }
                            }
                        }
                        TextField {
                            id: textValue
                            visible: row.modelData.kind === "text" && row.modelData.widget !== "font"
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            Layout.rightMargin: 20
                            text: row.value
                            color: Theme.text
                            font.pixelSize: Theme.fontSize
                            background: Rectangle {
                                implicitHeight: 34
                                radius: 8
                                color: Theme.control
                                border.color: textValue.activeFocus ? Theme.accent : Theme.track
                            }
                            onEditingFinished: if (text !== row.value)
                                dialog.actions.trigger("settings.set", { key: row.modelData.key, value: text })
                        }
                        Text {
                            visible: row.modelData.restartRequired
                            Layout.leftMargin: 20
                            text: qsTr("Takes effect the next time you open OpenLumière.")
                            color: Theme.textMuted
                            font.pixelSize: 11
                        }
                        Item { implicitHeight: 8 }
                        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.rowLine }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: list.count === 0 && dialog.keymapMatches === 0
                        text: qsTr("No option matches “%1”.").arg(dialog.query)
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontSize
                    }
                }
            }
        }
    }

    // Asks before restoring: it cannot be undone.
    Popup {
        id: confirmRestore
        objectName: "confirmRestore"
        property string category: ""
        function ask(category) {
            confirmRestore.category = category
            open()
        }
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 380
        modal: true
        padding: 20
        Overlay.modal: Rectangle { color: "#66000000" }
        background: Rectangle { radius: 12; color: Theme.panel; border.color: Theme.track }
        contentItem: ColumnLayout {
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: confirmRestore.category.length > 0
                      ? qsTr("Restore the defaults of “%1”?").arg(dialog.categoryTitle)
                      : qsTr("Restore all options to their defaults?")
                color: Theme.text
                font.pixelSize: 15
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                text: confirmRestore.category === "keyboard" || confirmRestore.category.length === 0
                      ? qsTr("Your changes are lost, shortcuts included. History and the volume stay.")
                      : qsTr("Your changes in this section are lost.")
                color: Theme.textDim
                font.pixelSize: Theme.smallFontSize
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8
                Button {
                    id: keep
                    focusPolicy: Qt.NoFocus
                    text: qsTr("Cancel")
                    onClicked: confirmRestore.close()
                    background: Rectangle { implicitHeight: 30; radius: 6; color: keep.hovered ? Theme.hover : Theme.control; border.color: Theme.track }
                    contentItem: Text { text: keep.text; color: Theme.text; font.pixelSize: Theme.smallFontSize; leftPadding: 12; rightPadding: 12; verticalAlignment: Text.AlignVCenter }
                }
                Button {
                    id: doRestore
                    objectName: "confirmRestoreButton"
                    focusPolicy: Qt.NoFocus
                    text: qsTr("Restore")
                    onClicked: {
                        dialog.actions.trigger("settings.restoreDefaults", confirmRestore.category)
                        confirmRestore.close()
                    }
                    background: Rectangle { implicitHeight: 30; radius: 6; color: doRestore.hovered ? Qt.lighter(Theme.accent, 1.1) : Theme.accent }
                    contentItem: Text { text: doRestore.text; color: Theme.textOnAccent; font.pixelSize: Theme.smallFontSize; font.weight: Font.DemiBold; leftPadding: 12; rightPadding: 12; verticalAlignment: Text.AlignVCenter }
                }
            }
        }
    }
}
