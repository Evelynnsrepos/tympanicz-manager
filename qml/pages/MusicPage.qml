// MusicPage: the Music destination (MAP.md): tabs My music (your Navidrome server: albums,
// playlists, liked songs, search, and what is kept on this device), Mixes (MixesPage), YouTube (YouTubePage) and Get music (GetMusicPage).
// Without a server the tab shows the same connect card as Settings › Connections.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

PageScaffold {
    id: page
    property string tab: "mine"  // mine, mixes, youtube, get
    property int mode: 0         // 0 albums, 1 playlists, 2 on this device
    property bool showingSongs: false
    property bool showingArtist: false   // an album opened from the artist page goes back to it
    property var saved: null     // {kind, id, title}: the open list of this device (OfflineMusic), else the server's songs
    readonly property var songs: saved ? (Downloads.count, Offline.songs(saved.kind, saved.id)) : Navidrome.songs
    readonly property string songsTitle: saved ? saved.title : Navidrome.songsTitle
    readonly property var savedLists: (Offline.songCount > 0 ? [{ kind: "all", id: "", title: qsTr("All saved songs"), count: Offline.songCount, saved: Offline.songCount, cover: "" }] : [])
                                      .concat(Offline.lists)
    function openTab(t) { tab = t }
    function showGrid(m) { mode = m; showingSongs = false; showingArtist = false }
    Connections { target: Nav; function onSongsRequested() { page.tab = "mine"; page.saved = null; page.showingArtist = false; page.showingSongs = true } }
    Connections { target: Nav; function onArtistRequested() { page.tab = "mine"; page.saved = null; page.showingSongs = false; page.showingArtist = true; artistView.trail = [] } }
    Connections { target: Nav; function onMixRequested(id) { page.tab = "mixes"; mixesPage.openId = id } }

    title: qsTr("Music")
    tabs: [["mine", qsTr("My music")], ["mixes", qsTr("Mixes")], ["youtube", qsTr("YouTube")], ["get", qsTr("Get music")]]
    currentTab: tab
    onTabActivated: (key) => tab = key

    readonly property bool listing: !showingSongs && !showingArtist
    // Where you are in here, for the phone's Back (BackTrail); null while it is still being looked up.
    readonly property var place: tab !== "mine" ? { tab: tab, mix: tab === "mixes" ? mixesPage.openId : "" }
        : showingSongs ? { tab: tab, artist: showingArtist, saved: !!saved, kind: saved ? saved.kind : Navidrome.songsKind,
                           id: saved ? saved.id : Navidrome.songsId, title: songsTitle }
        : showingArtist ? (Navidrome.artist.loading ? null : { tab: tab, artist: true, id: Navidrome.artist.id || "", name: Navidrome.artist.name || "", trail: artistView.trail })
        : { tab: tab, mode: mode }
    function show(p) {
        tab = p.tab
        if (tab === "mixes") mixesPage.openId = p.mix
        if (tab !== "mine") return
        showingArtist = !!p.artist
        showingSongs = p.kind !== undefined
        saved = p.saved ? { kind: p.kind, id: p.id, title: p.title } : null
        if (p.mode !== undefined) mode = p.mode
        else if (showingSongs) {
            if (saved || (Navidrome.songsKind === p.kind && Navidrome.songsId === p.id)) return
            if (p.kind === "album") Navidrome.openAlbum(p.id, p.title)
            else if (p.kind === "playlist") Navidrome.openPlaylist(p.id, p.title)
            else if (p.kind === "liked") Navidrome.openLiked()
            else Navidrome.search(p.id)
        } else {
            artistView.trail = p.trail
            if (Navidrome.artist.id !== p.id) Navidrome.openArtist(p.name, p.id)
        }
    }

    function load() { if (visible && Navidrome.signedIn && Navidrome.albums.length === 0) { Navidrome.loadAlbums(); Navidrome.loadPlaylists() } }
    onVisibleChanged: load()
    Component.onCompleted: load()

    // The header scrolls away with the list on screen, so the list gets the whole page (PageScaffold).
    flickable: tab === "mixes" ? mixesPage.view : tab === "youtube" ? youtubePage.view : tab === "get" ? getPage.view
             : showingSongs ? songList : showingArtist ? artistView : grid
    toolbar: tab === "mine" ? mineBar : tab === "get" ? getPage.bar : null

    Component {
        id: mineBar
        ColumnLayout {
            spacing: Theme.spacing

            // Not connected: the same card as Settings › Connections.
            NavidromeConnect { visible: !Navidrome.signedIn; Layout.fillWidth: true }

            Flow {
                visible: Navidrome.signedIn || Offline.songCount > 0
                Layout.fillWidth: true
                spacing: Theme.spacing * 0.6
                Chip { text: qsTr("Albums"); on: page.mode === 0 && page.listing; onClicked: page.showGrid(0) }
                Chip { text: qsTr("Playlists"); on: page.mode === 1 && page.listing; onClicked: { page.showGrid(1); Navidrome.loadPlaylists() } }
                Chip { text: qsTr("Liked songs"); on: page.showingSongs && !page.saved && Navidrome.songsKind === "liked"; onClicked: { page.saved = null; page.showingArtist = false; Navidrome.openLiked(); page.showingSongs = true } }
                Chip { text: qsTr("On this device"); on: page.mode === 2 && page.listing; onClicked: page.showGrid(2) }
            }
            RowLayout {
                // On phones an open list or artist gets this room; a search keeps its field.
                visible: Navidrome.signedIn && (page.listing ? page.mode !== 2 : !page.compact || (page.showingSongs && !page.saved && Navidrome.songsKind === ""))
                Layout.fillWidth: true
                TComboBox {
                    visible: page.mode === 0 && page.listing
                    model: [qsTr("Newest"), qsTr("A to Z"), qsTr("By artist"), qsTr("Most played"), qsTr("Recently played"), qsTr("Random")]
                    onActivated: Navidrome.loadAlbums(["newest", "alphabeticalByName", "alphabeticalByArtist", "frequent", "recent", "random"][currentIndex])
                }
                TField { Layout.fillWidth: true; placeholderText: qsTr("Search songs"); onAccepted: { page.saved = null; page.showingArtist = false; Navidrome.search(text); page.showingSongs = true } }
                IconButton {
                    visible: !Ui.phone
                    iconName: "plus"
                    tip: qsTr("Add files")
                    Accessible.name: tip
                    onClicked: Nav.addFiles()
                }
            }
            Text { visible: Navidrome.error.length > 0 && emptyView.mode !== "error"; text: Navidrome.error; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
    }

    StackLayout {
        anchors.fill: parent
        currentIndex: ["mine", "mixes", "youtube", "get"].indexOf(page.tab)

        // ---- My music ----
        Item {
            // Albums / playlists grid
            GridView {
                id: grid
                anchors.fill: parent
                visible: page.listing
                clip: true
                cellWidth: Ui.cellWidth(width)   // same tile size as Home and Library (law S5)
                cellHeight: cellWidth + 70
                model: page.mode === 0 ? Navidrome.albums : page.mode === 1 ? Navidrome.playlists : page.savedLists
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemCard {
                    required property var modelData
                    width: grid.cellWidth
                    height: grid.cellHeight
                    title: modelData.title
                    author: modelData.author || (page.mode === 2 && modelData.saved < modelData.count ? qsTr("%1 of %2 songs").arg(modelData.saved).arg(modelData.count) : qsTr("%1 songs").arg(modelData.songCount || modelData.count || 0))
                    cover: modelData.cover
                    menu: false   // shortcut: albums and playlists have no item menu yet; their songs do
                    onClicked: {
                        page.saved = page.mode === 2 ? modelData : null
                        if (page.mode === 0) Navidrome.openAlbum(modelData.id, modelData.title)
                        else if (page.mode === 1) Navidrome.openPlaylist(modelData.id, modelData.title)
                        page.showingSongs = true
                    }
                }
            }

            ArtistView {
                id: artistView
                visible: page.showingArtist && !page.showingSongs
                anchors.fill: parent
                compact: page.compact
                onBack: page.showingArtist = false
                onAlbumOpened: page.showingSongs = true
            }

            // Songs of the open album / playlist / search / saved list
            ListView {
                id: songList
                anchors.fill: parent
                visible: page.showingSongs
                clip: true
                spacing: 2
                model: page.songs
                ScrollBar.vertical: ScrollBar {}
                header: ColumnLayout {
                    width: ListView.view.width
                    spacing: Theme.spacing
                    RowLayout {
                        Layout.fillWidth: true
                        IconButton { iconName: "arrow-left"; tip: qsTr("Back"); Accessible.name: tip; onClicked: page.showingSongs = false }
                        Heading { Layout.fillWidth: true; text: page.songsTitle }
                    }
                    Flow {
                        visible: page.songs.length > 0
                        Layout.fillWidth: true
                        Layout.bottomMargin: Theme.spacing
                        spacing: Theme.spacing
                        TButton { iconName: "play"; text: qsTr("Play"); primary: true; onClicked: App.playList(page.songs, 0) }
                        TButton { iconName: "shuffle"; text: qsTr("Shuffle"); onClicked: App.playList(page.songs, Math.floor(Math.random() * page.songs.length), true) }
                        KeepOfflineButton {
                            readonly property var list: page.saved || { kind: Navidrome.songsKind, id: Navidrome.songsId }
                            visible: list.kind !== "" && list.kind !== "all"
                            kind: list.kind; listId: list.id; title: page.songsTitle
                        }
                        TButton { visible: !page.saved && Navidrome.songsKind === ""; iconName: "download"; text: qsTr("Download all"); onClicked: App.downloadSongs(page.songs) }
                    }
                }
                delegate: SongRow { songs: page.songs; compact: page.compact }
            }

            StateView {
                id: emptyView
                readonly property bool device: page.mode === 2
                anchors { fill: parent; topMargin: page.headerHeight }
                mode: !page.listing || grid.count > 0 || (!Navidrome.signedIn && !device) ? ""
                    : device ? "empty" : Navidrome.busy ? "loading" : Navidrome.error.length > 0 ? "error" : "empty"
                text: mode === "error" ? Navidrome.error
                    : device ? qsTr("No music on this device yet. Open an album or playlist and press Keep offline.")
                    : page.mode === 0 ? qsTr("Your music server has no albums yet.") : qsTr("No playlists on your music server yet.")
                actionText: mode === "error" ? qsTr("Try again") : page.mode === 0 ? qsTr("Get music") : ""
                onActed: if (mode === "error") { Navidrome.loadAlbums(); Navidrome.loadPlaylists() } else page.openTab("get")
            }
        }

        // ---- Mixes ----
        MixesPage { id: mixesPage }

        // ---- YouTube ----
        YouTubePage { id: youtubePage }

        // ---- Get music ----
        GetMusicPage { id: getPage }
    }
}
