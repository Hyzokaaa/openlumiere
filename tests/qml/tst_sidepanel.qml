// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtTest
import OpenLumiere.Ui
import OpenLumiere.Vm

Item {
    id: root
    width: 360
    height: 600

    Component {
        id: panelComponent
        SidePanel {
            anchors.fill: parent
            player: testPlayer
            shell: testShell
            actions: testActions
            playlist: testPlaylist
            subtitles: testSubtitles
        }
    }

    TestCase {
        name: "SidePanel"
        when: windowShown

        property var panel

        function init() {
            fixture.reset()
            testActions.trigger("view.togglePlaylist")
            panel = createTemporaryObject(panelComponent, root)
            verify(panel)
            waitForRendering(panel)
        }

        function test_playlistIsTheFirstTab() {
            verify(findChild(panel, "playlistTab").current)
            verify(!findChild(panel, "subtitlesTab").current)
        }

        function test_tabsSwitchPages() {
            mouseClick(findChild(panel, "subtitlesTab"))
            compare(testShell.panel, ShellVm.Subtitles)
            mouseClick(findChild(panel, "playlistTab"))
            compare(testShell.panel, ShellVm.Playlist)
            // Clicking the current tab does not close the panel.
            mouseClick(findChild(panel, "playlistTab"))
            compare(testShell.panel, ShellVm.Playlist)
        }

        function test_listShowsTheFolderAndPlaysOnDoubleClick() {
            const view = findChild(panel, "playlistView")
            tryCompare(view, "count", 3)
            tryCompare(testPlaylist, "currentIndex", 0)
            const third = view.itemAtIndex(2)
            verify(third)
            // One click selects the row but does not change the file.
            mouseClick(third)
            verify(third.selected)
            // Past the double-click interval, or the next two make a triple.
            wait(Qt.styleHints.mouseDoubleClickInterval + 100)
            compare(testPlaylist.currentIndex, 0)
            mouseDoubleClickSequence(third)
            tryCompare(testPlaylist, "currentIndex", 2)
            compare(testPlayer.title, "Salt and Ember")
        }

        function test_onlineSearchListsResultsAndUsesOne() {
            testActions.trigger("view.toggleSubtitlePanel")
            testActions.trigger("subtitles.search")
            fixture.reportSearch()
            const view = findChild(panel, "resultsView")
            tryCompare(view, "count", 2)
            compare(testSubtitles.providers.length, 3)
            testActions.trigger("subtitles.use", "s1:1")
            compare(fixture.pendingDownload(), "s1:1")
            fixture.finishDownload()
            tryVerify(() => testSubtitles.results[0].loaded)
        }

        // The shown one: a list that changes leaves old items around a moment.
        function visibleChild(item, name) {
            for (let i = 0; i < item.children.length; ++i) {
                const c = item.children[i]
                if (c.objectName === name && c.visible)
                    return c
                const found = visibleChild(c, name)
                if (found)
                    return found
            }
            return null
        }

        function test_manyTracksLeaveTheSearchInSight() {
            // A film with many subtitle tracks: they scroll, searching stays.
            testActions.trigger("view.toggleSubtitlePanel")
            const langs = ["kor", "spa", "fre", "eng", "chi", "ara", "dan", "per", "fin", "ind", "nno", "rum", "vie", "ger", "ita", "jpn", "por"]
            for (const l of langs)
                fixture.addSubtitleFile("/data/subtitles/Film." + l + ".srt")
            tryVerify(() => testPlayer.subtitleTracks.length >= langs.length)
            const list = findChild(panel, "trackList")
            tryVerify(() => list.interactive)           // it scrolls…
            verify(list.height < list.contentHeight)
            const search = findChild(panel, "searchButton")
            const at = search.mapToItem(panel, 0, 0)
            verify(at.y + search.height <= panel.height) // …and the search is in the panel
            verify(at.x + search.width <= panel.width)   // (not pushed out to the right)
            if (fixture.shotsDir.length > 0) {
                waitForRendering(panel)
                grabImage(root).save(fixture.shotsDir + "/panel-many-tracks.png")
            }
            console.log("DBG", search.enabled, search.visible, at.y, search.height, panel.height, testPlayer.hasMedia, list.height, list.contentHeight)
            mouseClick(search)                           // reachable: the search starts
            fixture.reportSearch()
            tryCompare(findChild(panel, "resultsView"), "count", 2)
        }

        function test_subtitleTabSaysWhatHappened() {
            testActions.trigger("view.toggleSubtitlePanel")
            // Files are named by language, embedded tracks say where they are.
            fixture.addSubtitleFile("/data/subtitles/Amber Tide.spa-MX.synced.srt")
            tryVerify(() => testPlayer.subtitleTracks.some(t => t.label === "Spanish (México) · synced"))
            // The one on screen can be adjusted from here.
            const adjust = findChild(panel, "adjustSection")
            tryVerify(() => adjust.visible)
            mouseClick(findChild(panel, "delayLater"))
            tryCompare(findChild(panel, "delayValue"), "text", "+0.10 s")
            testActions.trigger("subtitles.delayReset")
            verify(findChild(panel, "syncButton").enabled)

            // Results: one line about the sites.
            testActions.trigger("subtitles.search")
            fixture.reportSearch()
            fixture.endSearch()
            tryCompare(findChild(panel, "resultsView"), "count", 2)
            compare(findChild(panel, "searchSummary").text, "2 subtitles · from 2 sites · 1 did not answer")

            // A site with results is a filter: tap it out, and back.
            tryVerify(() => visibleChild(panel, "filter_opensubtitlescom") !== null)
            waitForRendering(panel)
            mouseClick(visibleChild(panel, "filter_opensubtitlescom"))
            tryCompare(findChild(panel, "resultsView"), "count", 1)
            compare(testSettings.value("subtitles.excludedProviders"), "opensubtitlescom")
            tryVerify(() => visibleChild(panel, "filter_opensubtitlescom") !== null)
            waitForRendering(panel)
            mouseClick(visibleChild(panel, "filter_opensubtitlescom"))
            tryCompare(findChild(panel, "resultsView"), "count", 2)
            compare(testSettings.value("subtitles.excludedProviders"), "")

            // Nobody answered: say so, and offer to try again.
            testActions.trigger("subtitles.search")
            fixture.reportNoAnswer()
            tryCompare(findChild(panel, "resultsView"), "count", 0)
            tryVerify(() => findChild(panel, "searchEmpty").text.indexOf("No site answered") === 0)
        }

        function test_zzScreenshots() {
            if (fixture.shotsDir.length === 0)
                skip("OL_QML_SHOTS not set")
            tryCompare(findChild(panel, "playlistView"), "count", 3)
            waitForRendering(panel)
            grabImage(root).save(fixture.shotsDir + "/panel-playlist.png")
            testActions.trigger("view.toggleSubtitlePanel")
            testActions.trigger("subtitles.search")
            fixture.addSubtitleFile("/data/subtitles/Amber Tide.spa-MX.synced.srt")
            testActions.trigger("subtitles.delayStep", 0.3)
            fixture.reportSearch()
            waitForRendering(panel)
            grabImage(root).save(fixture.shotsDir + "/panel-subtitles-searching.png")
            fixture.endSearch()
            tryCompare(findChild(panel, "resultsView"), "count", 2)
            waitForRendering(panel)
            grabImage(root).save(fixture.shotsDir + "/panel-subtitles.png")
            mouseClick(findChild(panel, "searchDetails"))
            waitForRendering(panel)
            grabImage(root).save(fixture.shotsDir + "/panel-subtitles-details.png")
            testActions.trigger("subtitles.search")
            fixture.reportNoAnswer()
            waitForRendering(panel)
            grabImage(root).save(fixture.shotsDir + "/panel-subtitles-noanswer.png")
        }
    }
}
