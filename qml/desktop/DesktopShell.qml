// DesktopShell: vertical taskbar (left or right), then the Stage (the page stack at home, Now
// playing as its south station) with the side channel strip and the player bar under it.
import QtQuick
import QtCore
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: shell
    objectName: "shell"
    property int page: 0   // 0 home, 1 library, 2 downloads, 3 settings, 5 stats, 7 music (4 and 6 are free)
    // Restore on start (MAP.md §5): the last destination, never a sheet or station. Tests start at Home.
    Settings { id: navState; category: "nav-desktop"; property int page: 0 }
    Component.onCompleted: if (Qt.application.arguments.indexOf("--ui-test") < 0) page = navState.page
    onPageChanged: navState.page = page

    function openItem(itemId) { itemDialog.open(itemId) }
    function openNowPlaying() { stage.go("south") }
    readonly property var places: ({ home: 0, library: 1, downloads: 2, settings: 3, playlists: 1, stats: 5, youtube: 7, spotify: 7, music: 7 })
    Connections {
        target: Nav
        function onSearchRequested() { stage.go("north") }
        function onItemRequested(id) { shell.openItem(id) }
        function onBackRequested() { if (itemDialog.visible) itemDialog.close(); else if (stage.away) stage.back() }
        function onPlaceRequested(place) {
            stage.back()
            shell.page = shell.places[place] ?? shell.page
            if (place === "youtube" || place === "spotify" || place === "music") musicPage.openTab(place === "music" ? "mine" : place)
        }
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
                // The reader is east of home, only while a book is open; it hides the player bar.
                readonly property bool reading: Reader.open || Reader.busy
                onReadingChanged: Qt.callLater(() => { if (reading) go("east"); else if (station === "east") back() })
                east: reading ? readerC : null
                Component {
                    id: readerC
                    Item {   // the left fifth stays free for the parked page card
                        ReaderContent {
                            anchors { fill: parent; leftMargin: parent.width / 5 + Theme.spacing * 4 }
                            onCloseRequested: { ReadAloud.stop(); Reader.close() }
                        }
                    }
                }
                north: Component {
                    SearchStation { objectName: "searchStation"; onDone: stage.back(); Component.onCompleted: focusField() }
                }

                SliceCut {
                    anchors.fill: parent
                    trigger: shell.page
                    StackLayout {
                        anchors.fill: parent
                        currentIndex: shell.page
                        HomePage { onOpenItem: (id) => shell.openItem(id) }
                        LibraryPage { onOpenItem: (id) => shell.openItem(id) }
                        DownloadsPage { onOpenItem: (id) => shell.openItem(id) }
                        SettingsPage {}
                        Item {}   // 4: was Playlists, now in Library
                        StatsPage {}
                        Item {}   // 6: was YouTube, now a Music tab
                        MusicPage { id: musicPage }
                    }
                }
            }

            // The south station has its own controls, so the strip and the bar step aside there.
            SideChannel { Layout.fillWidth: true; visible: p.loaded && stage.station !== "south" && stage.station !== "east" }

            PlayerBar {
                Layout.fillWidth: true
                visible: Player.loaded && stage.station !== "south" && stage.station !== "east"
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

    Peek {
        id: peek
        kind: taskbar.peekKind
        x: taskbar.parent.x + (App.taskbarRight ? taskbar.x - width - Theme.spacing : taskbar.x + taskbar.width + Theme.spacing)
        anchorY: taskbar.parent.y + taskbar.y + taskbar.peekY
    }
    ItemDialog { id: itemDialog }
}
