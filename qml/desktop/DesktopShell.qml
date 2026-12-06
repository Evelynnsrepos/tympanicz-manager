// DesktopShell: vertical taskbar (left or right), then the Stage (the page stack at home, Now
// playing as its south station) with the side channel strip and the player bar under it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: shell
    objectName: "shell"
    property int page: 0   // 0 home, 1 library, 2 downloads, 3 settings, 4 playlists, 5 stats, 6 youtube, 7 music

    function openItem(itemId) { itemDialog.open(itemId) }
    function openNowPlaying() { stage.go("south") }
    readonly property var places: ({ home: 0, library: 1, downloads: 2, settings: 3, playlists: 4, stats: 5, youtube: 6, music: 7 })
    Connections {
        target: Nav
        function onSearchRequested() { stage.go("north") }
        function onPlaceRequested(place) { stage.back(); shell.page = shell.places[place] ?? shell.page }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing * 1.5
        spacing: Theme.spacing * 2
        layoutDirection: App.taskbarRight ? Qt.RightToLeft : Qt.LeftToRight

        Taskbar {
            id: taskbar
            objectName: "taskbar"
            keepPeek: peek.hovered
            Layout.fillHeight: true
            Layout.preferredWidth: implicitWidth
            page: shell.page
            onNavigate: (p) => shell.page = p
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacing * 1.5

            Stage {
                id: stage
                objectName: "stage"
                Layout.fillWidth: true
                Layout.fillHeight: true
                south: Component {
                    NowPlayingStation { onOpenDetails: (id) => { stage.back(); shell.openItem(id) } }
                }
                north: Component {
                    SearchStation { objectName: "searchStation"; onDone: stage.back(); Component.onCompleted: focusField() }
                }

                StackLayout {
                    anchors.fill: parent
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
            }

            // The south station has its own controls, so the strip and the bar step aside there.
            SideChannel { Layout.fillWidth: true; visible: p.loaded && stage.station !== "south" }

            PlayerBar {
                Layout.fillWidth: true
                visible: Player.loaded && stage.station !== "south"
                onExpand: stage.go("south")
            }
        }

        // Wide: a docked column with the Now playing lists (a door, not a second home).
        Rectangle {
            visible: Ui.windowClass === "wide" && Player.loaded && stage.station !== "south"
            Layout.preferredWidth: 320
            Layout.fillHeight: true
            radius: Theme.radiusLarge
            color: Theme.surface
            NowPlayingPanel { anchors.fill: parent; anchors.margins: Theme.spacing * 1.5 }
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

    Peek {
        id: peek
        kind: taskbar.peekKind
        x: taskbar.parent.x + (App.taskbarRight ? taskbar.x - width - Theme.spacing : taskbar.x + taskbar.width + Theme.spacing)
        anchorY: taskbar.parent.y + taskbar.y + taskbar.peekY
    }
    ItemDialog { id: itemDialog }
    ReaderView {}
}
