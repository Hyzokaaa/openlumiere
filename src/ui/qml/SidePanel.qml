// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import OpenLumiere.Vm
import "Format.js" as Format

// Right panel with two pages: playlist (first, the usual one) and subtitles.
Rectangle {
    id: panel

    required property PlayerVm player
    required property ShellVm shell
    required property ActionsVm actions
    required property PlaylistVm playlist
    required property SubtitlesVm subtitles

    readonly property bool showingSubtitles: shell.panel === ShellVm.Subtitles

    color: Theme.glass(Theme.panel)
    // Never spill over the control bar, whatever the content.
    clip: true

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

    // A subtitle site: its state, and a tap leaves it out (or brings it
    // back) of the results and of later searches.
    component SiteChip: Rectangle {
        id: chip
        required property var site
        property string prefix: "site_"
        readonly property bool good: site.state === "done" && site.count > 0 && !site.excluded
        readonly property bool bad: !site.excluded && (site.state === "failed" || site.state === "timeout")
        objectName: prefix + site.id
        implicitWidth: chipText.implicitWidth + 18
        implicitHeight: chipText.implicitHeight + 8
        radius: height / 2
        color: site.excluded ? "transparent" : good ? Theme.accentSoft : bad ? "#2e2318" : Theme.hover
        border.color: site.excluded ? Theme.track : "transparent"
        ToolTip.visible: chipHover.hovered
        ToolTip.text: site.excluded ? qsTr("Left out. Tap to search it again.")
                                    : (site.error.length > 0 ? site.error + "\n" : "") + qsTr("Tap to leave it out of results and searches.")
        ToolTip.delay: 400
        HoverHandler { id: chipHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: panel.actions.trigger("subtitles.toggleProvider", chip.site.id) }
        Text {
            id: chipText
            anchors.centerIn: parent
            font.pixelSize: Theme.smallFontSize
            font.strikeout: chip.site.excluded
            color: chip.site.excluded ? Theme.textMuted : chip.good ? Qt.lighter(Theme.accent, 1.25) : chip.bad ? "#f4b77a" : Theme.textDim
            text: chip.site.name + " · " + (chip.site.excluded ? qsTr("left out") : ({
                "searching": qsTr("searching…"),
                "done": String(chip.site.count),
                "failed": qsTr("failed"),
                "timeout": qsTr("no answer"),
                "cancelled": qsTr("stopped"),
            })[chip.site.state])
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
            // As wide as the panel, whatever a long text inside would like.
            Layout.preferredWidth: 0
            Layout.minimumWidth: 0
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
            // As wide as the panel, whatever a long text inside would like.
            Layout.preferredWidth: 0
            Layout.minimumWidth: 0
            Layout.fillHeight: true
            spacing: 0

            // What is on screen, and what else there is.
            SectionTitle {
                Layout.margins: 16
                Layout.bottomMargin: 6
                text: qsTr("Tracks")
            }
            // A film may bring many tracks: they scroll in their own space,
            // so adjusting and searching stay in sight below.
            ListView {
                id: trackList
                objectName: "trackList"
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(contentHeight, Math.max(4 * 40, panel.height * 0.38))
                clip: true
                interactive: contentHeight > height
                boundsBehavior: Flickable.StopAtBounds
                model: panel.player.subtitleTracks
                ScrollBar.vertical: ScrollBar { policy: trackList.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
                // The one on screen in sight when the tab opens.
                function showCurrent() {
                    const tracks = panel.player.subtitleTracks
                    for (let i = 0; i < tracks.length; ++i)
                        if (tracks[i].selected) {
                            positionViewAtIndex(i, ListView.Contain)
                            return
                        }
                }
                onCountChanged: Qt.callLater(showCurrent)
                Connections {
                    target: panel
                    function onShowingSubtitlesChanged() { if (panel.showingSubtitles) Qt.callLater(trackList.showCurrent) }
                }
                delegate: Row_ {
                    id: trackRow
                    required property var modelData
                    width: ListView.view.width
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
                            elide: Text.ElideMiddle
                            color: Theme.text
                            font.pixelSize: Theme.fontSize
                            font.weight: trackRow.current ? Font.DemiBold : Font.Normal
                        }
                        Text {
                            text: trackRow.modelData.external ? qsTr("file") : qsTr("in the video")
                            color: Theme.textMuted
                            font.pixelSize: Theme.smallFontSize
                        }
                    }
                }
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
            SmallButton {
                Layout.leftMargin: 16
                Layout.topMargin: 8
                enabled: panel.player.hasMedia
                text: (panel.actions.language, panel.actions.title("subtitles.loadDialog"))
                onClicked: panel.actions.trigger("subtitles.loadDialog")
            }

            // Fixing the one on screen: when it shows, and against the audio.
            ColumnLayout {
                objectName: "adjustSection"
                visible: panel.player.subtitleSelected
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 18
                spacing: 8
                SectionTitle { text: qsTr("Adjust") }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text {
                        text: qsTr("Delay")
                        color: Theme.text
                        font.pixelSize: Theme.fontSize
                    }
                    Item { Layout.fillWidth: true }
                    SmallButton {
                        objectName: "delayEarlier"
                        Layout.preferredWidth: 34
                        text: "−"
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Show 0.1 s earlier")
                        ToolTip.delay: 500
                        onClicked: panel.actions.trigger("subtitles.delayStep", -0.1)
                    }
                    Text {
                        objectName: "delayValue"
                        Layout.preferredWidth: 60
                        horizontalAlignment: Text.AlignHCenter
                        text: Format.delay(panel.player.subtitleDelay, Qt.locale())
                        color: panel.player.subtitleDelay !== 0 ? Theme.accent : Theme.text
                        font.pixelSize: Theme.fontSize
                        font.features: { "tnum": 1 }
                    }
                    SmallButton {
                        objectName: "delayLater"
                        Layout.preferredWidth: 34
                        text: "+"
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Show 0.1 s later")
                        ToolTip.delay: 500
                        onClicked: panel.actions.trigger("subtitles.delayStep", 0.1)
                    }
                    SmallButton {
                        text: qsTr("Reset")
                        enabled: panel.player.subtitleDelay !== 0
                        onClicked: panel.actions.trigger("subtitles.delayReset")
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    SmallButton {
                        objectName: "syncButton"
                        text: panel.subtitles.syncing ? qsTr("Syncing…") : qsTr("Sync with the audio")
                        enabled: panel.subtitles.canSync
                        onClicked: panel.actions.trigger("subtitles.syncAudio")
                    }
                    Text {
                        Layout.fillWidth: true
                        // What is left beside the button, in as many lines
                        // as it takes (not the width of one long line).
                        Layout.preferredWidth: 0
                        visible: !panel.subtitles.canSync && !panel.subtitles.syncing
                        text: qsTr("Only subtitles from a file can be synced.")
                        color: Theme.textMuted
                        font.pixelSize: Theme.smallFontSize
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // Online search (SubHunter engine).
            RowLayout {
                visible: panel.subtitles.available
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 22
                Layout.bottomMargin: 6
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

            // One line about the sites; the details fold out.
            ColumnLayout {
                id: sites
                objectName: "searchStatus"
                visible: panel.subtitles.available && panel.subtitles.providers.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                spacing: 6
                readonly property var all: panel.subtitles.providers
                readonly property int answered: all.filter(p => !p.excluded && p.state !== "searching").length
                readonly property int found: all.filter(p => p.state === "done" && p.count > 0 && !p.excluded).length
                readonly property int silent: all.filter(p => !p.excluded && (p.state === "timeout" || p.state === "failed")).length
                readonly property int asked: all.filter(p => !p.excluded).length
                readonly property var filters: all.filter(p => p.excluded || (p.state === "done" && p.count > 0))
                property bool expanded: false
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        objectName: "searchSummary"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: Theme.textDim
                        font.pixelSize: Theme.smallFontSize
                        text: {
                            const searching = panel.subtitles.phase === "searching"
                            if (searching)
                                return qsTr("Searching %1 sites… (%2 answered)").arg(sites.asked).arg(sites.answered)
                            if (sites.asked > 0 && sites.silent === sites.asked)
                                return qsTr("No site answered")
                            if (results.count === 0)
                                return qsTr("No results")
                            let line = results.count === 1 ? qsTr("1 subtitle") : qsTr("%1 subtitles").arg(results.count)
                            line += " · " + (sites.found === 1 ? qsTr("from 1 site") : qsTr("from %1 sites").arg(sites.found))
                            if (sites.silent > 0)
                                line += " · " + (sites.silent === 1 ? qsTr("1 did not answer") : qsTr("%1 did not answer").arg(sites.silent))
                            return line
                        }
                    }
                    Text {
                        objectName: "searchDetails"
                        text: sites.expanded ? qsTr("Hide details") : qsTr("Details")
                        color: Theme.accent
                        font.pixelSize: Theme.smallFontSize
                        TapHandler { onTapped: sites.expanded = !sites.expanded }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                    }
                }
                // How far the search is.
                Rectangle {
                    visible: panel.subtitles.phase === "searching"
                    Layout.fillWidth: true
                    implicitHeight: 3
                    radius: 1.5
                    color: Theme.track
                    Rectangle {
                        width: parent.width * (sites.asked > 0 ? sites.answered / sites.asked : 0)
                        height: parent.height
                        radius: 1.5
                        color: Theme.accent
                        Behavior on width { NumberAnimation { duration: 200 } }
                    }
                }
                // Sites with results, and those left out: tap to filter.
                Flow {
                    objectName: "siteFilters"
                    visible: !sites.expanded && sites.filters.length > 0
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: sites.filters
                        delegate: SiteChip { required property var modelData; site: modelData; prefix: "filter_" }
                    }
                }
                Flow {
                    visible: sites.expanded
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: sites.all
                        delegate: SiteChip { required property var modelData; site: modelData }
                    }
                }
            }

            // Nothing to list: why, and what to do.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 16
                visible: panel.subtitles.available && results.count === 0 && panel.subtitles.phase !== "searching"
                         && panel.subtitles.phase !== "idle"
                spacing: 10
                Text {
                    objectName: "searchEmpty"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.textDim
                    font.pixelSize: Theme.fontSize
                    text: panel.subtitles.phase === "failed"
                          ? qsTr("The search failed: %1").arg(panel.subtitles.error)
                          : sites.asked > 0 && sites.silent === sites.asked
                            ? qsTr("No site answered in time. It may be your connection, or the sites are busy.")
                            : qsTr("No site has subtitles in %1 for this video.").arg(panel.subtitles.languagesText)
                }
                SmallButton {
                    visible: panel.subtitles.phase === "failed" || (sites.asked > 0 && sites.silent === sites.asked)
                    text: qsTr("Try again")
                    accent: true
                    onClicked: panel.actions.trigger("subtitles.search")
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

            }

            Item { visible: !panel.subtitles.available; Layout.fillHeight: true }
        }
    }
}
