// ArtistView: the page of one artist on the music server (Navidrome.artist): their albums, top songs,
// a few lines about them and similar artists of the library. Part of MusicPage, which shows an opened album.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Flickable {
    id: view
    readonly property var artist: Navidrome.artist
    readonly property var albums: artist.albums || []
    readonly property var similar: artist.similar || []
    readonly property var songs: artist.songs || []
    readonly property bool ranked: (artist.topSongs || []).length > 0   // else there is no ranking: some songs
    readonly property var topSongs: (ranked ? artist.topSongs : songs).slice(0, 5)
    property var trail: []       // the artists gone through to get here, for Back
    property bool compact: false
    signal back()
    signal albumOpened()

    function goBack() {
        if (trail.length === 0) { back(); return }
        const last = trail[trail.length - 1]
        trail = trail.slice(0, -1)
        Navidrome.openArtist(last.name, last.id)
    }

    clip: true
    contentHeight: column.implicitHeight
    onArtistChanged: if (artist.loading) contentY = -topMargin
    ScrollBar.vertical: ScrollBar {}

    component Tiles: Flow {
        id: tiles
        property var items: []
        signal picked(var item)
        Layout.fillWidth: true
        Repeater {
            model: tiles.items
            delegate: ItemCard {
                required property var modelData
                width: Ui.cellWidth(tiles.width)
                height: width + 70
                title: modelData.title
                author: modelData.year ? String(modelData.year) : ""
                cover: modelData.cover
                menu: false
                onClicked: tiles.picked(modelData)
            }
        }
    }

    ColumnLayout {
        id: column
        width: view.width
        spacing: Theme.spacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            IconButton { iconName: "arrow-left"; tip: qsTr("Back"); Accessible.name: tip; onClicked: view.goBack() }
            Cover {
                visible: !!view.artist.cover
                Layout.preferredWidth: view.compact ? 64 : 112
                Layout.preferredHeight: Layout.preferredWidth
                source: view.artist.cover || ""
                fallbackText: view.artist.name || ""
            }
            Heading { Layout.fillWidth: true; text: view.artist.name || "" }
        }
        Flow {
            visible: view.songs.length > 0
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton { iconName: "play"; text: qsTr("Play"); primary: true; onClicked: App.playList(view.songs, 0) }
            TButton { iconName: "shuffle"; text: qsTr("Shuffle"); onClicked: App.playList(view.songs, Math.floor(Math.random() * view.songs.length), true) }
        }
        StateView {
            visible: mode !== ""
            Layout.fillWidth: true
            Layout.preferredHeight: 240
            mode: view.artist.loading ? "loading" : view.artist.id ? "" : "empty"
            text: qsTr("This artist is not on your music server.")
        }

        Text {
            id: about
            property bool whole: false
            visible: text.length > 0
            Layout.fillWidth: true
            text: view.artist.about || ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: whole ? 1000 : 3
            elide: Text.ElideRight
            color: Theme.textMuted
            TapHandler { onTapped: about.whole = !about.whole }
        }

        Heading { level: 2; Layout.fillWidth: true; visible: view.topSongs.length > 0; text: view.ranked ? qsTr("Top songs") : qsTr("Songs") }
        Repeater {
            model: view.topSongs
            delegate: SongRow { Layout.fillWidth: true; songs: view.topSongs; compact: view.compact }
        }

        Heading { level: 2; Layout.fillWidth: true; visible: view.albums.length > 0; text: qsTr("Albums"); Layout.topMargin: Theme.spacing }
        Tiles { items: view.albums; onPicked: (a) => { Navidrome.openAlbum(a.id, a.title); view.albumOpened() } }

        Heading { level: 2; Layout.fillWidth: true; visible: view.similar.length > 0; text: qsTr("Similar artists in your library"); Layout.topMargin: Theme.spacing }
        Tiles {
            items: view.similar
            onPicked: (a) => {
                view.trail = view.trail.concat([{ id: view.artist.id, name: view.artist.name }])
                Navidrome.openArtist(a.title, a.id)
            }
        }
    }
}
