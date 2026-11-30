// MusicPage: music from your Navidrome server (albums, playlists, search, offline download) and,
// in the second tab, the "Get music" downloader (GetMusicPage).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    property int tab: 0          // 0 my music, 1 get music
    property int mode: 0         // 0 albums, 1 playlists
    property bool showingSongs: false

    onVisibleChanged: if (visible && Navidrome.signedIn && Navidrome.albums.length === 0) { Navidrome.loadAlbums(); Navidrome.loadPlaylists() }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        RowLayout {
            Layout.fillWidth: true
            Text { text: qsTr("Music"); color: Theme.text; font.pixelSize: Theme.fontSize * 1.5; font.bold: true; Layout.fillWidth: true }
            TButton { text: qsTr("My music"); primary: page.tab === 0; onClicked: page.tab = 0 }
            TButton { text: qsTr("Get music"); primary: page.tab === 1; onClicked: page.tab = 1 }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: page.tab

            // ---- My music ----
            ColumnLayout {
                spacing: Theme.spacing

                // Sign in
                GridLayout {
                    visible: !Navidrome.signedIn
                    Layout.fillWidth: true
                    columns: page.width > 600 ? 4 : 1
                    TField { id: ndUrl; Layout.fillWidth: true; text: Navidrome.serverUrl; placeholderText: "http://192.168.178.60:4533" }
                    TField { id: ndUser; Layout.fillWidth: true; text: Navidrome.username; placeholderText: qsTr("Username") }
                    TField { id: ndPass; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("Password"); onAccepted: signInBtn.clicked() }
                    TButton { id: signInBtn; text: qsTr("Sign in"); primary: true; enabled: !Navidrome.busy; onClicked: Navidrome.signIn(ndUrl.text, ndUser.text, ndPass.text) }
                }
                Text {
                    visible: !Navidrome.signedIn
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    color: Theme.textMuted
                    text: qsTr("Sign in to your Navidrome server (or any Subsonic-compatible one). Songs you get with \"Get music\" show up here.")
                }

                RowLayout {
                    visible: Navidrome.signedIn
                    Layout.fillWidth: true
                    TButton { text: qsTr("Albums"); primary: page.mode === 0 && !page.showingSongs; onClicked: { page.mode = 0; page.showingSongs = false } }
                    TButton { text: qsTr("Playlists"); primary: page.mode === 1 && !page.showingSongs; onClicked: { page.mode = 1; page.showingSongs = false; Navidrome.loadPlaylists() } }
                    ComboBox {
                        id: sortBox
                        visible: page.mode === 0 && !page.showingSongs
                        model: [qsTr("Newest"), qsTr("A to Z"), qsTr("By artist"), qsTr("Most played"), qsTr("Recently played"), qsTr("Random")]
                        onActivated: Navidrome.loadAlbums(["newest", "alphabeticalByName", "alphabeticalByArtist", "frequent", "recent", "random"][currentIndex])
                    }
                    TField { id: ndSearch; Layout.fillWidth: true; placeholderText: qsTr("Search songs"); onAccepted: { Navidrome.search(text); page.showingSongs = true } }
                }
                Text { visible: Navidrome.error.length > 0; text: Navidrome.error; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }
                BusyIndicator { visible: Navidrome.busy; running: visible; Layout.alignment: Qt.AlignHCenter }

                // Albums / playlists grid
                GridView {
                    id: grid
                    visible: Navidrome.signedIn && !page.showingSongs
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    cellWidth: width / Math.max(2, Math.floor(width / 170))
                    cellHeight: cellWidth + 70
                    model: page.mode === 0 ? Navidrome.albums : Navidrome.playlists
                    ScrollBar.vertical: ScrollBar {}
                    delegate: ItemCard {
                        required property var modelData
                        width: grid.cellWidth
                        height: grid.cellHeight
                        title: modelData.title
                        author: modelData.author || qsTr("%1 songs").arg(modelData.songCount)
                        cover: modelData.cover
                        onClicked: {
                            page.mode === 0 ? Navidrome.openAlbum(modelData.id, modelData.title) : Navidrome.openPlaylist(modelData.id, modelData.title)
                            page.showingSongs = true
                        }
                    }
                }

                // Songs of the open album / playlist / search
                RowLayout {
                    visible: page.showingSongs
                    Layout.fillWidth: true
                    IconButton { glyph: "←"; tip: qsTr("Back"); onClicked: page.showingSongs = false }
                    Text { Layout.fillWidth: true; text: Navidrome.songsTitle; color: Theme.text; font.bold: true; elide: Text.ElideRight }
                    TButton { text: qsTr("▶ Play"); enabled: Navidrome.songs.length > 0; onClicked: { Queue.shuffle = false; App.playList(Navidrome.songs, 0) } }
                    TButton { text: qsTr("Shuffle"); enabled: Navidrome.songs.length > 0; onClicked: { Queue.shuffle = true; App.playList(Navidrome.songs, Math.floor(Math.random() * Navidrome.songs.length)) } }
                    TButton { text: qsTr("⬇ All"); enabled: Navidrome.songs.length > 0; onClicked: App.downloadSongs(Navidrome.songs) }
                }
                ListView {
                    visible: page.showingSongs
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    model: Navidrome.songs
                    ScrollBar.vertical: ScrollBar {}
                    delegate: ItemDelegate {
                        id: row
                        required property var modelData
                        required property int index
                        // Downloads.downloads in the binding re-checks when a download finishes.
                        property bool saved: Downloads.downloads.length >= 0 && Downloads.isDownloaded(modelData.itemId)
                        width: ListView.view.width
                        onClicked: App.playList(Navidrome.songs, index)
                        contentItem: RowLayout {
                            spacing: Theme.spacing
                            Cover { Layout.preferredWidth: 44; Layout.preferredHeight: 44; source: row.modelData.cover; fallbackText: row.modelData.title }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Text { Layout.fillWidth: true; text: row.modelData.title; color: Player.itemId === row.modelData.itemId ? Theme.accent : Theme.text; elide: Text.ElideRight }
                                Text { Layout.fillWidth: true; text: row.modelData.author + " · " + App.formatTime(row.modelData.duration); color: Theme.textMuted; elide: Text.ElideRight }
                            }
                            IconButton { glyph: "⤵"; tip: qsTr("Play next"); onClicked: Queue.playNext(row.modelData) }
                            IconButton { glyph: "+"; tip: qsTr("Add to queue"); onClicked: Queue.add(row.modelData) }
                            IconButton {
                                glyph: row.saved ? "✓" : "⬇"
                                tip: row.saved ? qsTr("Downloaded (tap to remove)") : qsTr("Download for offline")
                                onClicked: row.saved ? Downloads.remove(row.modelData.itemId) : App.downloadSongs([row.modelData])
                            }
                        }
                        background: Rectangle { radius: Theme.radiusSmall; color: row.hovered ? Theme.surfaceAlt : "transparent" }
                    }
                }

                RowLayout {
                    visible: Navidrome.signedIn
                    Layout.fillWidth: true
                    CheckBox {
                        text: qsTr("Stream as AAC (for iPhone or mobile data)")
                        checked: Navidrome.transcode
                        onToggled: Navidrome.transcode = checked
                    }
                    Item { Layout.fillWidth: true }
                    Text { text: Navidrome.username + " @ " + Navidrome.serverUrl; color: Theme.textMuted; elide: Text.ElideMiddle; Layout.maximumWidth: 260 }
                    TButton { text: qsTr("Sign out"); onClicked: Navidrome.signOut() }
                }
            }

            // ---- Get music ----
            GetMusicPage {}
        }
    }
}
