// MobileShell: phone layout: tall top navigation (LineTabs), page stack, one floating mini player for both channels,
// full-screen now playing and item details. Reuses the shared pages.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: shell
    property int page: 0   // index into the page stack below
    // Which engine the mini player and full player show: the one that started playing last,
    // falling back to whichever still holds an item.
    property var active: Player
    readonly property var shown: active.loaded ? active : (Player.loaded ? Player : Mixer.side)
    readonly property var hidden: shown === Player ? Mixer.side : Player
    Connections { target: Player; function onPlayingChanged() { if (Player.playing) shell.active = Player } }
    Connections { target: Mixer.side; function onPlayingChanged() { if (Mixer.side.playing) shell.active = Mixer.side } }
    function openItem(itemId) { itemDialog.open(itemId) }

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

        // One mini player for whichever channel started last; the other one sits behind its swap cover.
        MiniPlayer {
            Layout.fillWidth: true
            visible: shell.shown.loaded
            player: shell.shown
            other: shell.hidden.loaded ? shell.hidden : null
            onExpand: nowPlaying.open()
            onSwap: shell.active = shell.hidden
        }
    }

    ItemDialog { id: itemDialog }
    ReaderView {}
    NowPlaying { id: nowPlaying; compact: true; player: shell.shown }
}
