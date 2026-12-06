// DesktopShell: vertical taskbar (left or right), the page stack with the player bar under it,
// and the now-playing overlay.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: shell
    objectName: "shell"
    property int page: 0   // 0 home, 1 library, 2 downloads, 3 settings, 4 playlists, 5 stats, 6 youtube, 7 music

    function openItem(itemId) { itemDialog.open(itemId) }
    function openNowPlaying() { nowPlaying.open() }
    Connections { target: Nav; function onSearchRequested() { shell.page = 1 } }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing * 1.5
        spacing: Theme.spacing * 2
        layoutDirection: App.taskbarRight ? Qt.RightToLeft : Qt.LeftToRight

        Taskbar {
            Layout.fillHeight: true
            Layout.preferredWidth: implicitWidth
            page: shell.page
            onNavigate: (p) => shell.page = p
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacing * 1.5

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: shell.page
                HomePage { onOpenItem: (id) => shell.openItem(id) }
                LibraryPage { onOpenItem: (id) => shell.openItem(id) }
                DownloadsPage { onOpenItem: (id) => shell.openItem(id) }
                SettingsPage {}
                PlaylistsPage { onOpenItem: (id) => shell.openItem(id) }
                StatsPage {}
                YouTubePage {}
                MusicPage {}
            }

            SideChannel { Layout.fillWidth: true }

            PlayerBar {
                Layout.fillWidth: true
                visible: Player.loaded
                onExpand: nowPlaying.open()
            }
        }
    }

    Rectangle {
        anchors { top: parent.top; horizontalCenter: parent.horizontalCenter; topMargin: Theme.spacing }
        visible: !Abs.online || Downloads.error.length > 0
        color: Theme.surface
        border.color: Theme.border
        radius: Theme.radiusSmall
        width: banner.implicitWidth + Theme.spacing * 3
        height: banner.implicitHeight + Theme.spacing * 1.5
        Text {
            id: banner
            anchors.centerIn: parent
            color: Theme.text
            text: !Abs.online ? qsTr("Offline – showing downloads. Progress will sync later.") : Downloads.error
        }
    }

    ItemDialog { id: itemDialog }
    ReaderView {}
    NowPlaying { id: nowPlaying }
}
