// MobileShell: the phone and tablet layout (docs/UI-PLAN.md §4). Compact: the page stack, the mini
// player card, and the bottom dock (Home, Library, Music, Search, More). Medium: a slim icon
// taskbar on the left instead of the dock. Pages draw their own section tabs (PageScaffold).
// Full-screen Now playing, item details and the reader open over it. Back closes the top sheet, then
// retraces the pages (BackTrail), and on the first one sends the app to the background, playing on.
import QtQuick
import QtCore
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: shell
    objectName: "shell"
    // index into the page stack below: 0 home, 1 library, 2 create, 3 downloads, 4 settings,
    // 5 stats, 7 music (6 is free)
    property int page: 0
    readonly property alias trail: trail
    // Restore on start (MAP.md §5): the last destination, never a sheet or station. Tests start at Home.
    Settings { id: navState; category: "nav-mobile"; property int page: 0 }
    Component.onCompleted: if (Qt.application.arguments.indexOf("--ui-test") < 0) page = navState.page
    onPageChanged: navState.page = page
    readonly property bool compact: Ui.windowClass === "compact"
    function openItem(itemId) { itemDialog.open(itemId) }
    function openNowPlaying() { nowPlaying.open() }
    function go(key) {
        if (key === "more") moreSheet.open()
        else if (key === "devices") remote.open()
        else if (key === "search") Nav.search()
        else page = key
    }

    readonly property var dockEntries: [[0, qsTr("Home"), "house"], [1, qsTr("Library"), "library-big"],
                                        [7, qsTr("Music"), "music"], ["search", qsTr("Search"), "search"],
                                        ["more", qsTr("More"), "ellipsis"]]
    readonly property var dockCurrent: [0, 1, 7].indexOf(page) >= 0 ? page : "more"
    readonly property var moreEntries: [[2, qsTr("Create audiobook"), "book-headphones"], [3, qsTr("Downloads"), "hard-drive-download"], [5, qsTr("Stats"), "chart-column"],
                                        ["devices", qsTr("Other devices"), "monitor-speaker"],
                                        [4, qsTr("Settings"), "settings"]]

    readonly property var places: ({ home: 0, library: 1, playlists: 1, make: 2, downloads: 3, settings: 4, stats: 5, mixes: 7, youtube: 7, music: 7 })
    Connections {
        target: Nav
        function onSearchRequested() { searchSheet.open() }
        function onItemRequested(id) { shell.openItem(id) }
        function onDevicesRequested() { remote.open() }
        function onBackRequested() {
            const sheet = Popups.top(shell.Window.window)
            if (sheet) sheet.close()
            else if (!trail.back()) App.moveTaskToBack()
        }
        function onPlaceRequested(place) {
            Popups.closeAll(shell.Window.window)   // or the page would open behind Now playing
            shell.page = shell.places[place] ?? shell.page
            if (["music", "mixes", "youtube"].includes(place)) musicPage.openTab(place === "music" ? "mine" : place)
        }
    }
    BackTrail {
        id: trail
        readonly property var views: ({ 1: libraryPage, 4: settingsPage, 7: musicPage })   // pages with places of their own
        here: ({ page: shell.page, view: views[shell.page] ? views[shell.page].place : {} })
        onShow: (place) => {
            if (place.view && views[place.page]) views[place.page].show(place.view)
            shell.page = place.page
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing

        SlimTaskbar {
            visible: !shell.compact
            Layout.fillHeight: true
            // Held sideways a phone has no height for all of them: the dock's five, the rest under More.
            entries: Ui.low ? shell.dockEntries : shell.dockEntries.slice(0, 4).concat(shell.moreEntries.slice(0, 4))
            bottomEntries: Ui.low ? [] : [shell.moreEntries[4]]
            current: Ui.low ? shell.dockCurrent : shell.page
            onActivated: (key) => shell.go(key)
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacing

            SliceCut {
                Layout.fillWidth: true
                Layout.fillHeight: true
                trigger: shell.page
                StackLayout {
                    anchors.fill: parent
                    currentIndex: shell.page
                    HomePage { onOpenItem: (id) => shell.openItem(id) }
                    LibraryPage { id: libraryPage; onOpenItem: (id) => shell.openItem(id) }
                    MakePage {}
                    DownloadsPage { onOpenItem: (id) => shell.openItem(id) }
                    SettingsPage { id: settingsPage }
                    StatsPage {}
                    Item {}   // 6: was YouTube, now a Music tab
                    MusicPage { id: musicPage }
                }
            }

            RemotePill {
                Layout.fillWidth: true
                onExpand: remote.open()
            }
            MiniPlayer {   // one card for both channels (CHANNELS.md §3)
                id: miniPlayer
                Layout.fillWidth: true
                visible: Player.loaded
                onExpand: nowPlaying.open()
            }

            BottomDock {
                id: dock
                visible: shell.compact
                Layout.fillWidth: true
                entries: shell.dockEntries
                current: shell.dockCurrent
                onActivated: (key) => shell.go(key)
            }
        }
    }

    // With --ui-test: where the emulator test taps (tests/android/run.sh), in pixels: Library, Music, the mini player.
    Timer {
        interval: 1000
        repeat: true
        running: Qt.application.arguments.indexOf("--ui-test") >= 0 && Qt.platform.os === "android"
        onTriggered: {
            // A little below the middle: before Android 15 the window starts under the status bar, so the tap lands higher.
            const at = (item, x) => {
                const p = item.mapToItem(null, item.width * x, item.height * 0.55)
                return Math.round(p.x * Screen.devicePixelRatio) + " " + Math.round(p.y * Screen.devicePixelRatio)
            }
            console.info("ui-test taps:", at(dock, 0.3), at(dock, 0.5), at(miniPlayer, 0.4))
        }
    }

    // Search: the station as a full-screen sheet; Back or the arrow closes it.
    Popup {
        id: searchSheet
        parent: Overlay.overlay
        width: parent.width
        height: parent.height
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        leftPadding: Ui.safe.left
        rightPadding: Ui.safe.right
        topPadding: Ui.safe.top
        bottomPadding: Ui.safe.bottom
        background: Rectangle { color: Theme.background }
        onOpened: search.focusField()
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.durShort } }
        exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Motion.durShort } }
        contentItem: Item {
            IconButton { id: searchClose; x: Theme.spacing; y: Ui.low ? Ui.margin : Theme.spacing; iconName: "chevron-down"; tip: qsTr("Close"); Accessible.name: tip; onClicked: searchSheet.close() }
            SearchStation {
                id: search
                // Held sideways the arrow stands beside the field, not above it.
                anchors { left: Ui.low ? searchClose.right : parent.left; right: parent.right; top: Ui.low ? parent.top : searchClose.bottom; bottom: parent.bottom }
                onDone: searchSheet.close()
            }
        }
    }
    MoreSheet { id: moreSheet; objectName: "moreSheet"; entries: shell.moreEntries; onActivated: (key) => shell.go(key) }
    RemoteSheet { id: remote }
    // Looks at the other devices only while the app is on screen.
    Binding { target: OtherDevices; property: "watching"; value: Qt.application.state === Qt.ApplicationActive }
    ItemDialog { id: itemDialog }
    ReaderView {}
    NowPlayingSheet { id: nowPlaying; onOpenDetails: (id) => shell.openItem(id) }
}
