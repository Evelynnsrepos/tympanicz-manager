// PlaylistsPage: your Audiobookshelf playlists and the library's collections; play, shuffle,
// remove entries, create and delete playlists. Shown as Library › Playlists & collections.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    signal openItem(string itemId)
    property var collections: []
    property var selected: null   // playlist or collection shown on the right; on phones in place of the list
    readonly property bool compact: Ui.windowClass === "compact"
    readonly property Flickable view: compact ? (selected ? detail : names) : null   // LibraryPage scrolls its header with it
    readonly property string openId: selected ? selected.id : ""
    function open(id) { selected = Abs.playlists.concat(collections).find(p => p.id === id) || null }

    function refresh() {
        if (!Abs.online) return
        Abs.fetchPlaylists()
        if (Library.libraryId.length) Abs.fetchCollections(Library.libraryId)
    }
    onVisibleChanged: if (visible) refresh()
    Connections {
        target: Abs
        function onCollectionsLoaded(libraryId, list) { page.collections = list }
        function onPlaylistsChanged() {
            // Keep the open playlist in sync after edits.
            if (page.selected && page.selected.items !== undefined)
                page.selected = Abs.playlists.find(p => p.id === page.selected.id) || null
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: Theme.spacing * 2

        ListView {
            id: names
            visible: !page.compact || page.selected === null
            Layout.preferredWidth: page.compact ? -1 : 280
            Layout.fillWidth: page.compact
            Layout.fillHeight: true
            clip: true
            model: Abs.playlists.concat(page.collections)
            header: ColumnLayout {   // part of the list, so it scrolls away on small screens
                width: ListView.view.width
                spacing: Theme.spacing
                Heading { level: 2; text: qsTr("Playlists") }
                RowLayout {
                    Layout.bottomMargin: Theme.spacing
                    TField { id: newName; Layout.fillWidth: true; placeholderText: qsTr("New playlist") }
                    TButton {
                        text: "+"
                        enabled: newName.text.length > 0 && Library.libraryId.length > 0
                        onClicked: { Abs.createPlaylist(newName.text, Library.libraryId); newName.text = "" }
                    }
                }
            }
            delegate: ItemDelegate {
                required property var modelData
                width: ListView.view.width
                onClicked: page.selected = modelData
                contentItem: RowLayout {
                    Icon { name: modelData.items !== undefined ? "list-music" : "list"; color: Theme.accent }
                    Text { Layout.fillWidth: true; text: modelData.name; color: Theme.text; elide: Text.ElideRight }
                    Text { text: (modelData.items || modelData.books || []).length; color: Theme.textMuted }
                }
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: page.selected && page.selected.id === modelData.id ? Theme.surfaceAlt
                         : parent.hovered ? Theme.surfaceAlt : "transparent"
                }
            }
        }

        ListView {
            id: detail
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: page.selected !== null
            clip: true
            readonly property var entries: page.selected ? Abs.playlistEntries(page.selected) : []
            readonly property bool isPlaylist: page.selected !== null && page.selected.items !== undefined
            model: entries
            header: ColumnLayout {
                width: ListView.view.width
                spacing: Theme.spacing
                RowLayout {
                    Layout.fillWidth: true
                    IconButton { visible: page.compact; iconName: "arrow-left"; tip: qsTr("Back"); Accessible.name: tip; onClicked: page.selected = null }
                    Text { Layout.fillWidth: true; text: page.selected ? page.selected.name : ""; color: Theme.text; font.pixelSize: Theme.fontSize * 1.4; font.bold: true; elide: Text.ElideRight }
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.bottomMargin: Theme.spacing
                    spacing: Theme.spacing
                    TButton { iconName: "play"; text: qsTr("Play"); primary: true; enabled: detail.entries.length > 0; onClicked: App.playList(detail.entries, 0) }
                    TButton {
                        iconName: "shuffle"; text: qsTr("Shuffle")
                        enabled: detail.entries.length > 1
                        onClicked: App.playList(detail.entries, Math.floor(Math.random() * detail.entries.length), true)
                    }
                    TButton { iconName: "download"; text: qsTr("Download"); enabled: detail.entries.length > 0; onClicked: { App.downloadSongs(detail.entries); Nav.toast(qsTr("Downloading %1").arg(page.selected.name)) } }
                    TButton { visible: detail.isPlaylist; text: qsTr("Delete"); onClicked: { Abs.deletePlaylist(page.selected.id); page.selected = null } }
                }
            }
            delegate: ItemDelegate {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width
                onClicked: App.playList(ListView.view.model, index)
                contentItem: RowLayout {
                    Cover { Layout.preferredWidth: 40; Layout.preferredHeight: 40; source: Abs.coverUrl(row.modelData.itemId); fallbackText: row.modelData.title }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.fillWidth: true; text: row.modelData.title; color: Theme.text; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: row.modelData.author; color: Theme.textMuted; elide: Text.ElideRight }
                    }
                    IconButton { iconName: "info"; onClicked: page.openItem(row.modelData.itemId) }
                    IconButton {
                        iconName: "x"
                        visible: page.selected && page.selected.items !== undefined
                        onClicked: Abs.removeFromPlaylist(page.selected.id, row.modelData.itemId, row.modelData.episodeId)
                    }
                }
                background: Rectangle { radius: Theme.radiusSmall; color: row.hovered ? Theme.surfaceAlt : "transparent" }
            }
        }
        Text {
            visible: page.selected === null && !page.compact
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: Abs.online ? qsTr("Pick a playlist or collection") : qsTr("Playlists need a connection to your server")
            color: Theme.textMuted
        }
    }
}
