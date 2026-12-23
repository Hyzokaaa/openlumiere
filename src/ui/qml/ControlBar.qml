// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenLumiere.Vm
import "Format.js" as Format

// Bottom bar of the D2 design: progress on top, transport on the left,
// tracks, speed, volume and view buttons on the right. Narrow windows drop
// the least used items first.
Rectangle {
    id: bar

    required property PlayerVm player
    required property ShellVm shell
    required property ActionsVm actions
    required property PlaylistVm playlist
    property ThumbnailsVm thumbnails: null

    // Something in the bar is being used: keep it on screen.
    readonly property bool busy: hover.hovered
    signal contextMenuRequested()

    color: Theme.glass(Theme.bar)
    implicitHeight: column.implicitHeight + 22

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.line
    }

    HoverHandler { id: hover }

    // The empty parts of the bar move the window too.
    DragHandler {
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
        onActiveChanged: if (active && !bar.shell.fullscreen) bar.Window.window.startSystemMove()
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: bar.contextMenuRequested()
    }

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top }
        anchors { leftMargin: 16; rightMargin: 16; topMargin: 12 }
        spacing: 6

        SeekBar {
            objectName: "seekBar"
            Layout.fillWidth: true
            duration: bar.player.duration
            position: bar.player.position
            thumbnails: bar.thumbnails
            onSeekRequested: seconds => bar.actions.trigger("playback.seekTo", seconds)
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            IconButton {
                objectName: "playButton"
                tip: bar.player.paused ? qsTr("Play") : qsTr("Pause")
                iconPath: bar.player.paused || !bar.player.hasMedia ? Icons.playFilled : Icons.pauseFilled
                filledIcon: true
                enabled: bar.player.hasMedia
                // Disc and symbol drawn together on one centre (as separate
                // background and content they ended up a few pixels apart).
                background: Item {}
                contentItem: Item {
                    implicitWidth: Theme.buttonSize
                    implicitHeight: Theme.buttonSize
                    Rectangle {
                        anchors.centerIn: parent
                        width: 36
                        height: 36
                        radius: 18
                        color: Theme.text
                    }
                    SvgIcon {
                        anchors.centerIn: parent
                        // The play triangle sits half a unit left of its
                        // box: its weight is on the left, so this looks centred.
                        path: bar.player.paused || !bar.player.hasMedia ? "M6.5 5v14l12 -7z" : Icons.pauseFilled
                        filled: true
                        color: "#111216"
                    }
                }
                onClicked: bar.actions.trigger("playback.togglePause")
            }
            IconButton {
                visible: bar.width > 560
                objectName: "previousButton"
                tip: qsTr("Previous")
                iconPath: Icons.previous
                enabled: bar.playlist.currentIndex > 0
                onClicked: bar.actions.trigger("playlist.previous")
            }
            IconButton {
                visible: bar.width > 560
                tip: qsTr("Stop")
                iconPath: Icons.stopFilled
                filledIcon: true
                iconSize: 18
                enabled: bar.player.hasMedia
                onClicked: bar.actions.trigger("playback.stop")
            }
            IconButton {
                visible: bar.width > 560
                objectName: "nextButton"
                tip: qsTr("Next")
                iconPath: Icons.next
                enabled: bar.playlist.currentIndex >= 0 && bar.playlist.currentIndex < bar.playlist.count - 1
                onClicked: bar.actions.trigger("playlist.next")
            }
            IconButton {
                objectName: "openButton"
                tip: (bar.actions.language, bar.actions.title("file.openDialog"))
                iconPath: Icons.folder
                onClicked: bar.actions.trigger("file.openDialog")
            }
            Text {
                objectName: "timeText"
                Layout.leftMargin: 8
                text: Format.time(bar.player.position) + " / " + Format.time(bar.player.duration)
                color: Theme.textDim
                font.pixelSize: Theme.fontSize
                font.features: { "tnum": 1 }
            }

            Item { Layout.fillWidth: true }

            IconButton {
                visible: bar.width > 460
                tip: bar.player.muted ? qsTr("Unmute") : qsTr("Mute")
                implicitWidth: 36
                iconPath: bar.player.muted ? Icons.muted : Icons.volume
                onClicked: bar.actions.trigger("audio.toggleMute")
            }
            VolumeSlider {
                visible: bar.width > 640
                volume: bar.player.volume
                muted: bar.player.muted
                onVolumeRequested: percent => bar.actions.trigger("audio.setVolume", percent)
            }
            Item { implicitWidth: 8 }

            IconButton {
                tip: qsTr("More options")
                iconPath: Icons.moreFilled
                filledIcon: true
                onClicked: bar.contextMenuRequested()
            }
            IconButton {
                objectName: "playlistButton"
                tip: qsTr("Playlist")
                iconPath: Icons.playlist
                checked: bar.shell.panel !== ShellVm.None
                // Opens the list; with any page of the panel open, closes it
                // (the panel has no close button of its own).
                onClicked: bar.actions.trigger(bar.shell.panel === ShellVm.None ? "view.togglePlaylist" : "view.closePanel")
            }
            IconButton {
                tip: bar.shell.fullscreen ? qsTr("Exit fullscreen") : qsTr("Fullscreen")
                iconPath: bar.shell.fullscreen ? Icons.exitFullscreen : Icons.fullscreen
                onClicked: bar.actions.trigger("view.toggleFullscreen")
            }
        }
    }
}
