// MobileShell: phone layout: tall top navigation (LineTabs), page stack, floating mini player,
// full-screen now playing and item details. Reuses the shared pages.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: shell
    objectName: "shell"
    property int page: 0   // index into the page stack below
    function openItem(itemId) { itemDialog.open(itemId) }
    function openNowPlaying() { nowPlaying.open() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing

        // Top navigation: tall labels, the open page carries the vertical accent line.
        LineTabs {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacing / 2
            level: 2
            model: [[0, qsTr("Home")], [1, qsTr("Library")], [2, qsTr("Playlists")], [7, qsTr("Music")], [6, qsTr("YouTube")],
                    [3, qsTr("Downloads")], [5, qsTr("Stats")], [4, qsTr("Settings")]]
            current: shell.page
            onActivated: (key) => shell.page = key
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: shell.page
            HomePage { onOpenItem: (id) => shell.openItem(id) }
            LibraryPage { onOpenItem: (id) => shell.openItem(id) }
            PlaylistsPage { onOpenItem: (id) => shell.openItem(id) }
            DownloadsPage { onOpenItem: (id) => shell.openItem(id) }
            SettingsPage {}
            StatsPage {}
            YouTubePage {}
            MusicPage {}
        }

        MiniPlayer {   // one card for both channels (CHANNELS.md §3)
            Layout.fillWidth: true
            visible: Player.loaded
            onExpand: nowPlaying.open()
        }
    }

    ItemDialog { id: itemDialog }
    ReaderView {}
    NowPlayingSheet { id: nowPlaying; onOpenDetails: (id) => shell.openItem(id) }
}
