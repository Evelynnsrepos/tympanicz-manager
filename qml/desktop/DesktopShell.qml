// DesktopShell: sidebar navigation (libraries, downloads, settings), the page stack,
// the bottom player bar and the now-playing overlay.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: shell
    property int page: 0   // 0 home, 1 library, 2 downloads, 3 settings, 4 playlists, 5 stats, 6 youtube

    function openItem(itemId) { itemDialog.open(itemId) }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing * 1.5
        spacing: Theme.spacing * 1.5

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacing * 1.5

            Sidebar {
                Layout.fillHeight: true
                Layout.preferredWidth: 220
                page: shell.page
                onNavigate: (p) => shell.page = p
            }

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
            }
        }

        SideChannel { Layout.fillWidth: true; Layout.margins: Theme.spacing / 2 }

        PlayerBar {
            Layout.fillWidth: true
            visible: Player.loaded
            onExpand: nowPlaying.open()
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
