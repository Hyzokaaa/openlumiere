// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenLumiere.Vm

// Right panel with two pages: playlist (first, the usual one) and subtitles.
Rectangle {
    id: panel

    required property PlayerVm player
    required property ShellVm shell
    required property ActionsVm actions
    required property PlaylistVm playlist
    required property SubtitlesVm subtitles

    readonly property bool showingSubtitles: shell.panel === ShellVm.Subtitles

    color: Theme.panel

    Rectangle {
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: 1
        color: Theme.line
    }

    component Tab: Button {
        id: tab
        property bool current: false
        implicitHeight: 44
        focusPolicy: Qt.NoFocus
        background: Rectangle {
            color: "transparent"
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 2
                color: tab.current ? Theme.accent : "transparent"
            }
        }
        contentItem: Text {
            text: tab.text
            color: tab.current ? Theme.text : Theme.textMuted
            font.pixelSize: 14
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component SmallButton: Button {
        id: small
        property bool accent: false
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        background: Rectangle {
            implicitHeight: 32
            radius: 6
            color: small.accent ? (small.hovered ? Qt.lighter(Theme.accent, 1.1) : Theme.accent)
                                : (small.hovered && small.enabled ? Theme.hover : Theme.control)
            border.color: small.accent ? "transparent" : Theme.track
            opacity: small.enabled ? 1 : 0.5
        }
        contentItem: Text {
            text: small.text
            color: small.accent ? Theme.textOnAccent : (small.enabled ? Theme.text : Theme.textMuted)
            font.pixelSize: Theme.smallFontSize
            font.weight: small.accent ? Font.DemiBold : Font.Normal
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            leftPadding: 10
            rightPadding: 10
        }
    }

    component SectionTitle: Text {
        color: Theme.textMuted
        font.pixelSize: Theme.smallFontSize
        font.weight: Font.DemiBold
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 0.5
    }

    component Row_: Rectangle {
        id: row
        property bool current: false
        property bool selected: false
        property alias hovered: rowHover.hovered
        implicitHeight: 40
        color: current ? Theme.accentSoft : selected ? Theme.selected : (rowHover.hovered ? Theme.hover : "transparent")
        HoverHandler { id: rowHover }
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 1
            color: Theme.rowLine
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 1
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 8
            Layout.topMargin: 6
            spacing: 4

            Tab {
                objectName: "playlistTab"
                text: qsTr("Playlist")
                current: !panel.showingSubtitles
                onClicked: if (!current) panel.actions.trigger("view.togglePlaylist")
            }
            Tab {
                objectName: "subtitlesTab"
                text: qsTr("Subtitles")
                current: panel.showingSubtitles
                onClicked: if (!current) panel.actions.trigger("view.toggleSubtitlePanel")
            }
            // No close button: the list button on the bar closes it.
            Item { Layout.fillWidth: true; implicitHeight: 44 }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }

        // Playlist page: the files of the folder of what is playing.
        ColumnLayout {
            visible: !panel.showingSubtitles
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 16
                Layout.bottomMargin: 8
                spacing: 2
                visible: panel.playlist.count > 0
                SectionTitle { text: qsTr("Same folder") }
                FitText {
                    Layout.fillWidth: true
                    text: panel.playlist.folderName + " · "
                          + (panel.playlist.count === 1 ? qsTr("1 file") : qsTr("%1 files").arg(panel.playlist.count))
                    elide: Text.ElideMiddle
                    color: Theme.textMuted
                    font.pixelSize: Theme.smallFontSize
                }
            }

            ListView {
                id: list
                objectName: "playlistView"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: panel.playlist.items
                currentIndex: panel.playlist.currentIndex
                boundsBehavior: Flickable.StopAtBounds
                highlightFollowsCurrentItem: false
                onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
                // The row picked with one click (the first half of a double
                // click); view state only, the playing file is currentIndex.
                property int selectedIndex: -1
                onCountChanged: selectedIndex = -1

                delegate: Row_ {
                    id: entry
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    implicitHeight: modelData.current ? 56 : 44
                    current: modelData.current
                    selected: list.selectedIndex === entry.index
                    // One click selects, a double click plays: a single click
                    // is too easy to make by accident while scrolling.
                    MouseArea {
                        anchors.fill: parent
                        onClicked: list.selectedIndex = entry.index
                        onDoubleClicked: panel.actions.trigger("playlist.play", entry.index)
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 12
                        Item {
                            implicitWidth: 24
                            implicitHeight: 16
                            SvgIcon {
                                anchors.centerIn: parent
                                visible: entry.current
                                path: Icons.playFilled
                                filled: true
                                size: 16
                                color: Theme.accent
                            }
                            Text {
                                anchors.centerIn: parent
                                visible: !entry.current
                                text: entry.index + 1
                                color: Theme.textMuted
                                font.pixelSize: Theme.smallFontSize
                                font.features: { "tnum": 1 }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            FitText {
                                Layout.fillWidth: true
                                text: entry.modelData.name
                                elide: Text.ElideMiddle
                                color: Theme.text
                                font.pixelSize: Theme.fontSize
                                font.weight: entry.current ? Font.DemiBold : Font.Normal
                            }
                            Text {
                                visible: entry.current
                                text: panel.player.paused ? qsTr("Paused") : qsTr("Playing")
                                color: Theme.textDim
                                font.pixelSize: Theme.smallFontSize
                            }
                        }
                    }
                }
            }

            Text {
                visible: panel.playlist.count === 0
                Layout.fillWidth: true
                Layout.margins: 16
                text: qsTr("Open a video to list the other files in its folder.")
                wrapMode: Text.WordWrap
                color: Theme.textMuted
                font.pixelSize: Theme.smallFontSize
            }
            Item { visible: panel.playlist.count === 0; Layout.fillHeight: true }
        }

        // Subtitles page.
        ColumnLayout {
            visible: panel.showingSubtitles
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            SectionTitle {
                Layout.margins: 16
                Layout.bottomMargin: 6
                text: qsTr("Tracks")
            }
            Row_ {
                id: offRow
                Layout.fillWidth: true
                current: !panel.player.subtitleSelected
                TapHandler { onTapped: panel.actions.trigger("tracks.selectSubtitle", -1) }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 12
                    SvgIcon { path: Icons.check; size: 16; color: Theme.accent; opacity: offRow.current ? 1 : 0 }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Off")
                        color: Theme.textDim
                        font.pixelSize: Theme.fontSize
                    }
                }
            }
            Repeater {
                model: panel.player.subtitleTracks
                delegate: Row_ {
                    id: trackRow
                    required property var modelData
                    Layout.fillWidth: true
                    current: modelData.selected
                    TapHandler { onTapped: panel.actions.trigger("tracks.selectSubtitle", trackRow.modelData.id) }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 12
                        SvgIcon { path: Icons.check; size: 16; color: Theme.accent; opacity: trackRow.current ? 1 : 0 }
                        FitText {
                            Layout.fillWidth: true
                            text: trackRow.modelData.label
                            elide: Text.ElideRight
                            color: Theme.text
                            font.pixelSize: Theme.fontSize
                            font.weight: trackRow.current ? Font.DemiBold : Font.Normal
                        }
                        Text {
                            text: trackRow.modelData.external ? qsTr("file") : trackRow.modelData.codec.toUpperCase()
                            color: Theme.textMuted
                            font.pixelSize: Theme.smallFontSize
                        }
                    }
                }
            }
            SmallButton {
                Layout.leftMargin: 16
                Layout.topMargin: 8
                enabled: panel.player.hasMedia
                text: (panel.actions.language, panel.actions.title("subtitles.loadDialog"))
                onClicked: panel.actions.trigger("subtitles.loadDialog")
            }

            // Online search (SubHunter engine).
            RowLayout {
                visible: panel.subtitles.available
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 18
                Layout.bottomMargin: 8
                SectionTitle { text: qsTr("Search online") }
                Item { Layout.fillWidth: true }
                SmallButton {
                    objectName: "searchButton"
                    readonly property bool searching: panel.subtitles.phase === "searching"
                    text: searching ? qsTr("Stop") : (panel.subtitles.phase === "idle" ? qsTr("Search") : qsTr("Search again"))
                    accent: !searching
                    enabled: searching || panel.player.hasMedia
                    onClicked: panel.actions.trigger(searching ? "subtitles.cancelSearch" : "subtitles.search")
                }
            }

            Flow {
                visible: panel.subtitles.available && panel.subtitles.providers.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                spacing: 6
                Repeater {
                    model: panel.subtitles.providers
                    delegate: Rectangle {
                        id: chip
                        required property var modelData
                        readonly property bool good: modelData.state === "done" && modelData.count > 0
                        readonly property bool bad: modelData.state === "failed" || modelData.state === "timeout"
                        implicitWidth: chipText.implicitWidth + 18
                        implicitHeight: chipText.implicitHeight + 6
                        radius: height / 2
                        color: good ? "#1c2a27" : bad ? "#2e2318" : Theme.hover
                        ToolTip.visible: chipHover.hovered && modelData.error.length > 0
                        ToolTip.text: modelData.error
                        HoverHandler { id: chipHover }
                        Text {
                            id: chipText
                            anchors.centerIn: parent
                            font.pixelSize: Theme.smallFontSize
                            color: chip.good ? "#7ee2cf" : chip.bad ? "#f4b77a" : Theme.textDim
                            text: chip.modelData.name + " · " + ({
                                "searching": qsTr("searching…"),
                                "done": String(chip.modelData.count),
                                "failed": qsTr("failed"),
                                "timeout": qsTr("no answer"),
                                "cancelled": qsTr("stopped"),
                            })[chip.modelData.state]
                        }
                    }
                }
            }

            ListView {
                id: results
                objectName: "resultsView"
                visible: panel.subtitles.available
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: 10
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: panel.subtitles.results
                delegate: Row_ {
                    id: resultRow
                    required property var modelData
                    width: ListView.view.width
                    implicitHeight: 56
                    current: modelData.loaded
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 12
                        spacing: 10
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            FitText {
                                Layout.fillWidth: true
                                text: resultRow.modelData.name
                                elide: Text.ElideMiddle
                                color: Theme.text
                                font.pixelSize: Theme.fontSize
                                font.weight: resultRow.current ? Font.DemiBold : Font.Normal
                            }
                            FitText {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                color: Theme.textMuted
                                font.pixelSize: Theme.smallFontSize
                                text: [({ "hash": qsTr("Exact file"), "release": qsTr("Same release"),
                                          "title": qsTr("Title and episode") })[resultRow.modelData.matchedBy],
                                       resultRow.modelData.score + " %",
                                       resultRow.modelData.language,
                                       resultRow.modelData.provider].join(" · ")
                            }
                        }
                        Text {
                            visible: resultRow.current
                            text: qsTr("Loaded")
                            color: Theme.accent
                            font.pixelSize: Theme.smallFontSize
                            font.weight: Font.DemiBold
                        }
                        SmallButton {
                            visible: !resultRow.current
                            text: resultRow.modelData.busy ? qsTr("Loading…") : qsTr("Use")
                            enabled: !panel.subtitles.busy
                            onClicked: panel.actions.trigger("subtitles.use", resultRow.modelData.id)
                        }
                    }
                }

                Text {
                    anchors.fill: parent
                    anchors.margins: 16
                    visible: results.count === 0
                    wrapMode: Text.WordWrap
                    color: Theme.textMuted
                    font.pixelSize: Theme.smallFontSize
                    text: {
                        switch (panel.subtitles.phase) {
                        case "searching": return qsTr("Searching…")
                        case "failed": return qsTr("Search failed: %1").arg(panel.subtitles.error)
                        case "finished": return qsTr("No subtitles found in these languages.")
                        default: return ""
                        }
                    }
                }
            }

            Item { visible: !panel.subtitles.available; Layout.fillHeight: true }

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }
            Text {
                Layout.fillWidth: true
                Layout.margins: 16
                text: panel.subtitles.canSync
                      ? qsTr("Delay: right click › Subtitles (Z / X). Out of sync? Right click › Subtitles › Sync with the audio.")
                      : qsTr("Delay: right click › Subtitles (Z / X). Only subtitles loaded from a file can be synced with the audio, not the ones inside the video.")
                wrapMode: Text.WordWrap
                color: Theme.textMuted
                font.pixelSize: Theme.smallFontSize
            }
        }
    }
}
