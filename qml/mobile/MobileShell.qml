// MobileShell: phone layout: page stack, mini player above a bottom navigation bar,
// full-screen now playing and item details. Reuses the shared pages.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: shell
    property int page: 0   // index into the page stack below
    function openItem(itemId) { itemDialog.open(itemId) }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing

        // Library picker for the Library tab (the sidebar does this on desktop).
        ComboBox {
            Layout.fillWidth: true
            visible: shell.page === 1 && Abs.libraries.length > 1
            model: Abs.libraries
            textRole: "name"
            currentIndex: Abs.libraries.findIndex(l => l.id === Library.libraryId)
            onActivated: Library.libraryId = Abs.libraries[currentIndex].id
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

        MiniPlayer {
            Layout.fillWidth: true
            visible: Player.loaded
            onExpand: nowPlaying.open()
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            Repeater {
                model: [[0, "⌂", qsTr("Home")], [1, "▤", qsTr("Library")], [2, "♫", qsTr("Playlists")], [7, "♪", qsTr("Music")], [6, "▶", qsTr("YouTube")],
                        [3, "↓", qsTr("Downloads")], [4, "⚙", qsTr("Settings")]]
                AbstractButton {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 56
                    onClicked: shell.page = modelData[0]
                    contentItem: Column {
                        spacing: 2
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData[1]; font.pixelSize: 20; color: shell.page === modelData[0] ? Theme.accent : Theme.textMuted }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData[2]; font.pixelSize: Theme.fontSize * 0.75; color: shell.page === modelData[0] ? Theme.accent : Theme.textMuted }
                    }
                }
            }
        }
    }

    ItemDialog { id: itemDialog }
    ReaderView {}
    NowPlaying { id: nowPlaying; compact: true }
}
