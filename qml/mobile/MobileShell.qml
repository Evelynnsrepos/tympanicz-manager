// MobileShell: the phone and tablet layout (docs/UI-PLAN.md §4). Compact: the page stack, the mini
// player card, and the bottom dock (Home, Library, Music, Search, More). Medium: a slim icon
// taskbar on the left instead of the dock. Pages draw their own section tabs (PageScaffold).
// Full-screen Now playing, item details and the reader open over it. Android Back steps back to
// Home, then sends the app to the background so playback keeps going.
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
            for (const sheet of [itemDialog, searchSheet, nowPlaying, moreSheet, remote])
                if (sheet.visible) { sheet.close(); return }
            shell.page = 0
        }
        function onPlaceRequested(place) {
            shell.page = shell.places[place] ?? shell.page
            if (["music", "mixes", "youtube"].includes(place)) musicPage.openTab(place === "music" ? "mine" : place)
        }
    }
    Shortcut {
        sequence: "Back"
        onActivated: shell.page !== 0 ? shell.page = 0 : App.moveTaskToBack()
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing

        SlimTaskbar {
            visible: !shell.compact
            Layout.fillHeight: true
            entries: shell.dockEntries.slice(0, 4).concat(shell.moreEntries.slice(0, 4))
            bottomEntries: [shell.moreEntries[4]]
            current: shell.page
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
                    LibraryPage { onOpenItem: (id) => shell.openItem(id) }
                    MakePage {}
                    DownloadsPage { onOpenItem: (id) => shell.openItem(id) }
                    SettingsPage {}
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
                Layout.fillWidth: true
                visible: Player.loaded
                onExpand: nowPlaying.open()
            }

            BottomDock {
                visible: shell.compact
                Layout.fillWidth: true
                entries: shell.dockEntries
                current: [0, 1, 7].indexOf(shell.page) >= 0 ? shell.page : "more"
                onActivated: (key) => shell.go(key)
            }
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
        padding: 0
        background: Rectangle { color: Theme.background }
        onOpened: search.focusField()
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.durShort } }
        exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Motion.durShort } }
        contentItem: Item {
            IconButton { id: searchClose; x: Theme.spacing; y: Theme.spacing; iconName: "chevron-down"; tip: qsTr("Close"); Accessible.name: tip; onClicked: searchSheet.close() }
            SearchStation {
                id: search
                anchors { left: parent.left; right: parent.right; top: searchClose.bottom; bottom: parent.bottom }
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
