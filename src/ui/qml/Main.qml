// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtCore
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Window
import OpenLumiere.Vm
import OpenLumiere.Video

// Player window (design D2). Windowed: the bar sits under the video and
// stays, the panel beside it. Fullscreen: both float over the video and show
// when the pointer nears their edge. The title shows from the top edge in
// both; the cursor hides when still.
Window {
    id: root

    required property PlayerVm player
    required property ShellVm shell
    required property OsdVm osd
    required property ActionsVm actions
    required property PlaylistVm playlist
    required property SubtitlesVm subtitles
    required property SettingsVm settings
    required property UpdatesVm updates
    required property KeymapVm keymap
    property ThumbnailsVm thumbnails: null
    property PictureVm picture: null
    required property RecentVm recent
    required property url source
    // > 0: open/close stress test, quits when done.
    required property int cycles

    property int completedCycles: 0
    property bool pointerIdle: false

    // Each bar shows on its own when the pointer moves near its edge (top:
    // title bar; bottom: control bar, in fullscreen; right: the open panel,
    // in fullscreen), and stays while the pointer is on it or something needs
    // it. A moving pointer elsewhere shows only the cursor; a second of
    // stillness hides them (paused too). Nothing loaded: all shown.
    readonly property real revealMargin: 48

    // Nothing loaded, for the controls: a moment without media between one
    // file and the next (playlist, next/previous) does not count, or the
    // bars would flash and move the panel on every change.
    property bool empty: true
    Timer {
        id: emptyDelay
        interval: 500
        onTriggered: root.empty = !root.player.hasMedia
    }
    Connections {
        target: root.player
        function onHasMediaChanged() {
            if (root.player.hasMedia) {
                emptyDelay.stop()
                root.empty = false
            } else {
                emptyDelay.restart()
            }
        }
    }
    readonly property bool pointerActive: !pointerIdle && pointer.hovered
    readonly property point pointerPos: pointer.last

    // Over the panel the top and bottom bars show only from the very edge,
    // so they do not appear and push the list while the pointer works in
    // it; once shown they stay while the pointer is in the panel. The panel
    // makes room for whichever bar is shown (it moves when one arrives).
    readonly property real edgeMargin: 8
    readonly property bool pointerOverPanel: panelShown && pointer.hovered && pointerPos.x >= content.width - sidePanel.width
    property bool topShown: true
    property bool bottomShown: true
    // A tap on a touch screen shows the bars for a while (no pointer hovers).
    property bool touchShown: false
    Timer {
        id: touchTimer
        interval: 4000
        onTriggered: root.touchShown = false
    }

    function updateBars() {
        const y = pointerPos.y
        const inTop = pointerActive && y <= titleBar.height + revealMargin
                      && (!pointerOverPanel || y <= edgeMargin || topShown)
        topShown = empty || titleBar.busy || contextMenu.visible || inTop || resizeEdges.topHovered || touchShown
                   || (topShown && pointerOverPanel && panelBusy)
        const inBottom = pointerActive && y >= content.height - controlBar.height - revealMargin
                         && (!pointerOverPanel || y >= content.height - edgeMargin || bottomShown)
        bottomShown = !shell.fullscreen || empty || controlBar.busy || contextMenu.visible || inBottom || touchShown
                      || (bottomShown && pointerOverPanel && panelBusy)
    }
    readonly property var barInputs: [pointerActive, pointerPos, pointerOverPanel, panelBusy, titleBar.busy,
                                      controlBar.busy, contextMenu.visible, empty, shell.fullscreen, resizeEdges.topHovered,
                                      content.height, touchShown]
    onBarInputsChanged: updateBars()
    // The bar and the panel float over the video (instead of beside it).
    // Only fullscreen: see-through panels never cover the picture.
    readonly property bool overVideo: shell.fullscreen
    readonly property bool panelShown: panelOpen && (!shell.fullscreen || panelBusy || panelPeek
                                        || (pointerActive && pointerPos.x >= content.width - sidePanel.width - revealMargin))
    // The cursor shows while it moves.
    readonly property bool cursorVisible: !pointerIdle || empty || topShown || controlBar.busy || panelBusy

    readonly property bool panelOpen: shell.panel !== ShellVm.None
    // Under the pointer or being typed in: the panel stays.
    readonly property bool panelBusy: panelOpen && (panelHover.hovered || inPanel(activeFocusItem))
    // Just opened (also by a key): shown until the pointer rests.
    property bool panelPeek: false

    function inPanel(item) {
        for (let i = item; i; i = i.parent)
            if (i === sidePanel)
                return true
        return false
    }
    onPanelOpenChanged: if (panelOpen) { panelPeek = true; wake() }

    function wake() {
        pointerIdle = false
        idleTimer.restart()
    }

    // Stay on top: never, while a video plays, or always (a setting).
    readonly property string stayOnTop: { settings.revision; return settings.value("interface.stayOnTop") }
    // Off while a file dialog is open, or the dialog would open beneath us.
    readonly property bool onTop: !openDialog.visible && !subtitleDialog.visible && !frameDialog.visible
                                  && (stayOnTop === "always" || (stayOnTop === "playing" && player.hasMedia && !player.paused))
    // Applied by the app (main.cpp) as the platform needs: on X11 a window
    // flag only counts when the window is shown, so it asks the window
    // manager directly instead.

    // Our own title bar and frame (Linux, Windows), unless the setting asks
    // for the system's; macOS keeps its native bar.
    readonly property bool ownFrame: Qt.platform.os !== "osx" && settings.value("interface.windowFrame") !== "system"
    flags: ownFrame ? (Qt.Window | Qt.FramelessWindowHint) : Qt.Window

    width: 1280
    height: 720
    minimumWidth: 480
    minimumHeight: 300
    visible: true
    color: Theme.window
    title: player.title.length > 0 ? player.title + " — OpenLumière" : "OpenLumière"
    // Maximized survives a trip through fullscreen.
    property bool wasMaximized: false
    visibility: shell.fullscreen ? Window.FullScreen : (wasMaximized ? Window.Maximized : Window.Windowed)
    // The window manager may leave fullscreen or maximize by itself.
    onVisibilityChanged: v => {
        shell.syncFullscreen(v === Window.FullScreen)
        if (v === Window.Maximized || v === Window.Windowed)
            wasMaximized = v === Window.Maximized
    }

    Component.onCompleted: {
        Theme.settings = settings // colours follow Options › Appearance
        if (source.toString().length > 0)
            actions.trigger("file.open", source)
    }

    Timer {
        id: idleTimer
        interval: Theme.idleMs
        running: true
        onTriggered: { root.pointerIdle = true; root.panelPeek = false }
    }

    Item {
        id: content
        anchors.fill: parent

        HoverHandler {
            id: pointer
            // Qt Quick resends hover events with every new video frame even
            // when the mouse is still: only a real move wakes the controls.
            property point last: Qt.point(-1, -1)
            onPointChanged: {
                const p = point.scenePosition
                if (Math.abs(p.x - last.x) + Math.abs(p.y - last.y) < 3)
                    return
                last = p
                root.wake()
            }
            cursorShape: root.cursorVisible ? Qt.ArrowCursor : Qt.BlankCursor
        }

        Item {
            id: videoArea
            objectName: "videoArea"
            anchors {
                left: parent.left
                top: parent.top
                // Fullscreen: they float over the video instead.
                right: root.panelOpen && !root.overVideo ? sidePanel.left : parent.right
                bottom: root.overVideo ? parent.bottom : controlBar.top
            }
            clip: true

            Loader {
                id: surfaceLoader
                anchors.fill: parent
                sourceComponent: VideoSurface {
                    backend: root.player.engine
                    // Fullscreen: the bar floats over the video while shown,
                    // so subtitles rise above it and drop back when it hides.
                    bottomInset: root.overVideo && root.bottomShown ? controlBar.height : 0
                }
            }

            // Drag anywhere on the video to move the window.
            // Not under Options: its sliders and lists win.
            DragHandler {
                target: null
                // A finger slides through the video instead (TouchGestures).
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
                enabled: !settingsDialog.visible
                grabPermissions: PointerHandler.CanTakeOverFromHandlersOfDifferentType | PointerHandler.ApprovesTakeOverByAnything
                onActiveChanged: if (active && !root.shell.fullscreen) root.startSystemMove()
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                // Not a finger: a tap is not a right click (a long press is).
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
                onTapped: contextMenu.popup()
            }

            TouchGestures {
                objectName: "touchGestures"
                anchors.fill: parent
                duration: root.player.duration
                position: root.player.position
                onControlsToggled: {
                    root.touchShown = !root.touchShown
                    if (root.touchShown)
                        touchTimer.restart()
                }
                onSeekBy: seconds => root.actions.trigger("playback.seek", seconds)
                onPauseToggled: root.actions.trigger("playback.togglePause")
                onSeekTo: seconds => root.actions.trigger("playback.seekTo", seconds)
                onMenuRequested: at => contextMenu.popup(this, at.x, at.y)
            }

            // The part of the video nothing covers: the panel and the bar
            // float over it when they are see-through or in fullscreen.
            // Messages and cards go here, never under them.
            Item {
                id: clearArea
                objectName: "clearArea"
                anchors.fill: parent
                anchors.rightMargin: root.overVideo && root.panelShown ? sidePanel.width : 0
                anchors.bottomMargin: root.overVideo && root.bottomShown ? controlBar.height : 0
            }

            // Nothing loaded: how to start.
            Column {
                anchors.centerIn: clearArea
                visible: root.empty && root.cycles === 0
                spacing: 14

                SvgIcon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    path: Icons.folder
                    size: 40
                    color: Theme.textMuted
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: root.player.error.length > 0 ? qsTr("Could not play the file") : qsTr("Open a video")
                    color: Theme.text
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, clearArea.width - 48)
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: root.player.error.length > 0 ? root.player.error
                          : qsTr("Drop a file here or press %1.").arg((root.actions.language, root.actions.shortcut("file.openDialog")))
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSize
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    focusPolicy: Qt.NoFocus
                    text: (root.actions.language, root.actions.title("file.openDialog"))
                    onClicked: root.actions.trigger("file.openDialog")
                    background: Rectangle {
                        implicitHeight: 36
                        radius: 8
                        color: parent.hovered ? Qt.lighter(Theme.accent, 1.1) : Theme.accent
                    }
                    contentItem: Text {
                        text: parent.text
                        color: Theme.textOnAccent
                        font.pixelSize: Theme.fontSize
                        font.weight: Font.DemiBold
                        leftPadding: 16
                        rightPadding: 16
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            Text {
                id: stats
                visible: root.shell.statsVisible
                anchors { left: parent.left; top: parent.top; margins: 16; topMargin: 56 }
                color: "white"
                style: Text.Outline
                styleColor: "black"
                font.family: "monospace"
                font.pixelSize: 13
                text: {
                    const s = root.player.stats
                    return [
                        "hwdec      " + (s.hwdec || "no"),
                        "codec      " + (s.codec || "-"),
                        "size       " + s.width + "x" + s.height + "  " + s.pixelFormat,
                        "fps        " + Number(s.fps).toFixed(2),
                        "dropped    " + s.droppedFrames + " vo / " + s.decoderDroppedFrames + " dec",
                        "time       " + root.player.position.toFixed(1) + " / " + root.player.duration.toFixed(1),
                        "engine     " + s.engineVersion,
                        root.cycles > 0 ? "cycles     " + root.completedCycles + "/" + root.cycles : "",
                    ].join("\n")
                }
            }

            // A new version is out (never over a playing video).
            UpdatePrompt {
                id: updatePrompt
                objectName: "updatePrompt"
                z: 3
                anchors { right: clearArea.right; top: clearArea.top; margins: 20; topMargin: 56 }
                actions: root.actions
                updates: root.updates
            }

            // Transient messages: volume, speed, tracks…
            Rectangle {
                id: osdBox
                // Below the title line, so a long message never covers it;
                // below the update prompt when it shows.
                anchors { right: clearArea.right; top: clearArea.top; margins: 20
                          topMargin: updatePrompt.visible ? 56 + updatePrompt.height + 12 : 56 }
                width: osdText.implicitWidth + 28
                height: osdText.implicitHeight + 16
                radius: 8
                color: "#c0000000"
                opacity: root.osd.visible ? 1 : 0
                visible: opacity > 0
                Behavior on opacity { NumberAnimation { duration: 180 } }

                Text {
                    id: osdText
                    anchors.centerIn: parent
                    color: "white"
                    font.pixelSize: 20
                    text: root.osd.text
                }
            }
        }

        // Frosted glass behind the see-through bar and panel: the frame
        // stretched over the whole window and blurred, so each panel glows
        // with the colours of the scene next to it (in fullscreen, of what
        // it covers). Only while they are see-through and shown.
        ShaderEffectSource {
            id: videoTexture
            sourceItem: surfaceLoader.item
            live: true
            visible: false
            recursive: false
            // Rendered only while a backdrop uses it.
            enabled: barGlass.visible || panelGlass.visible
            hideSource: false
        }
        component Backdrop: Item {
            id: backdrop
            required property Item panel
            x: panel.x
            y: panel.y
            width: panel.width
            height: panel.height
            opacity: panel.opacity
            visible: Theme.blur && panel.visible && surfaceLoader.item !== null && root.player.hasMedia
            clip: true
            MultiEffect {
                source: videoTexture
                x: -backdrop.x
                y: -backdrop.y
                width: content.width
                height: content.height
                blurEnabled: true
                blur: 1.0
                blurMax: 48
                autoPaddingEnabled: false
            }
        }
        Backdrop { id: barGlass; objectName: "barGlass"; panel: controlBar }
        Backdrop { id: panelGlass; objectName: "panelGlass"; panel: sidePanel }

        TitleBar {
            id: titleBar
            objectName: "titleBar"
            z: 2
            // Full width, over the video and above the panel.
            anchors { left: parent.left; right: parent.right; top: parent.top }
            actions: root.actions
            shell: root.shell
            title: root.player.title.length > 0 ? root.player.title : "OpenLumière"
            position: root.playlist.count > 1 && root.playlist.currentIndex >= 0
                      ? (root.playlist.currentIndex + 1) + " / " + root.playlist.count : ""
            stayOnTop: root.stayOnTop
            windowButtons: root.ownFrame
            updateVersion: root.updates.version
            maximized: root.visibility === Window.Maximized
            opacity: root.topShown ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 200 } }
            onMinimizeRequested: root.actions.trigger("view.minimize")
            onMaximizeRequested: root.actions.trigger("view.toggleMaximize")
            onCloseRequested: root.actions.trigger("app.quit")
        }

        ControlBar {
            id: controlBar
            objectName: "controlBar"
            player: root.player
            shell: root.shell
            actions: root.actions
            playlist: root.playlist
            thumbnails: root.thumbnails
            // Full width: the panel ends above it.
            anchors {
                left: parent.left
                right: parent.right
                bottom: parent.bottom
            }
            opacity: root.bottomShown ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 200 } }
            onContextMenuRequested: contextMenu.popup()
        }

        SidePanel {
            id: sidePanel
            objectName: "sidePanel"
            playlist: root.playlist
            subtitles: root.subtitles
            player: root.player
            shell: root.shell
            actions: root.actions
            // Fullscreen: floats over the video, shown from the right edge.
            opacity: root.panelShown ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 200 } }
            width: Theme.panelWidth
            anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
            anchors.topMargin: root.topShown ? titleBar.height : 0
            anchors.bottomMargin: root.bottomShown ? controlBar.height : 0
            Behavior on anchors.topMargin { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
            Behavior on anchors.bottomMargin { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }

            HoverHandler { id: panelHover }
            // Clicks on its empty parts stay in the panel, not on the video
            // beneath it.
            MouseArea {
                z: -1
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
            }
        }

        ResizeEdges {
            id: resizeEdges
            anchors.fill: parent
            z: 10
            visible: root.ownFrame && root.visibility === Window.Windowed
        }

        DropArea {
            id: drop
            anchors.fill: parent
            onEntered: drag => drag.accept(Qt.CopyAction)
            onDropped: drop => {
                if (drop.hasUrls && drop.urls.length > 0)
                    root.actions.trigger("file.open", drop.urls[0])
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: 12
                visible: drop.containsDrag
                radius: 12
                color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.25)
                border.color: Theme.accent
                border.width: 2
                Text {
                    anchors.centerIn: parent
                    text: qsTr("Drop to open")
                    color: Theme.text
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                }
            }
        }
    }

    SettingsDialog {
        id: settingsDialog
        settings: root.settings
        actions: root.actions
        updates: root.updates
        keymap: root.keymap
    }

    PlayerMenu {
        id: contextMenu
        actions: root.actions
        player: root.player
        shell: root.shell
        recent: root.recent
        picture: root.picture
    }

    FileDialog {
        id: openDialog
        title: qsTr("Open video")
        nameFilters: [
            qsTr("Videos (%1)").arg("*.mkv *.mp4 *.m4v *.webm *.avi *.mov *.wmv *.ts *.m2ts *.mpg *.mpeg *.flv *.ogv"),
            qsTr("All files (*)"),
        ]
        onAccepted: root.actions.trigger("file.open", selectedFile)
    }

    FileDialog {
        id: subtitleDialog
        title: qsTr("Load subtitle file")
        nameFilters: [
            qsTr("Subtitles (%1)").arg("*.srt *.ass *.ssa *.vtt *.sub *.sup"),
            qsTr("All files (*)"),
        ]
        onAccepted: root.actions.trigger("subtitles.load", selectedFile)
    }

    // The frame on screen, as a lossless PNG at the video's own size.
    FileDialog {
        id: frameDialog
        title: qsTr("Save frame as image")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "png"
        nameFilters: [qsTr("PNG image (*.png)")]
        currentFolder: StandardPaths.writableLocation(StandardPaths.PicturesLocation)
        onAccepted: root.actions.trigger("video.saveFrame", selectedFile)
    }

    Connections {
        target: root.shell
        // Opening the subtitles panel searches right away: one click less.
        function onPanelChanged() {
            if (root.shell.panel === ShellVm.Subtitles && root.subtitles.available
                    && root.subtitles.phase === "idle" && root.actions.isEnabled("subtitles.search"))
                root.actions.trigger("subtitles.search")
        }
        function onOpenFileRequested() { openDialog.open() }
        function onSettingsRequested() { settingsDialog.open() }
        function onMinimizeRequested() { root.showMinimized() }
        function onToggleMaximizeRequested() {
            root.wasMaximized = root.visibility !== Window.Maximized
            if (root.wasMaximized)
                root.showMaximized()
            else
                root.showNormal()
        }
        function onLoadSubtitleRequested() { subtitleDialog.open() }
        function onSaveFrameRequested() {
            // Still on the frame being saved while choosing where.
            root.actions.trigger("playback.pause")
            frameDialog.selectedFile = frameDialog.currentFolder + "/" + encodeURIComponent(root.player.frameFileName())
            frameDialog.open()
        }
    }

    // Stress test: tear down surface and file, bring both back, repeat.
    Connections {
        target: root.player
        function onFileLoaded() {
            if (root.cycles > 0)
                closeTimer.restart()
        }
    }

    Timer {
        id: closeTimer
        interval: 400
        onTriggered: {
            surfaceLoader.active = false
            root.actions.trigger("playback.stop")
            root.completedCycles += 1
            console.info("cycle", root.completedCycles, "of", root.cycles)
            if (root.completedCycles >= root.cycles)
                Qt.quit()
            else
                reopenTimer.restart()
        }
    }

    Timer {
        id: reopenTimer
        interval: 100
        onTriggered: {
            surfaceLoader.active = true
            root.actions.trigger("file.open", root.source)
        }
    }
}
