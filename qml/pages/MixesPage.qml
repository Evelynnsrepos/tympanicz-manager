// MixesPage: Music › Mixes: your own playlists that hold songs from your music server and YouTube
// together. The list of playlists (new, import), then one playlist: play, shuffle, rename, reorder.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    readonly property Flickable view: mix ? list : mixes   // the list on screen; MusicPage scrolls its header with it
    property string openId: ""   // the playlist on screen, "" for the list
    readonly property var mix: Mixes.playlists.find(m => m.id === openId) || null
    readonly property var songs: mix ? Mixes.songs(mix.id) : []
    readonly property var playable: songs.filter(s => !s.wanted)

    function play(itemId) { App.playList(playable, Math.max(0, playable.findIndex(s => s.itemId === itemId))) }
    // Edits rebuild the list; stay where the eye was.
    function edit(change) { const y = list.contentY; change(); list.contentY = Math.max(list.originY - list.topMargin, Math.min(y, list.originY + list.contentHeight - list.height)) }
    function removeSong(song, index) {
        const id = openId
        edit(() => Mixes.removeAt(id, index))
        Nav.toast(qsTr("Removed %1").arg(song.title), qsTr("Undo"), () => Mixes.add(id, song, index))
    }
    function removeMix() {
        const name = mix.name, removed = Mixes.remove(openId)
        openId = ""
        Nav.toast(qsTr("Deleted %1").arg(name), qsTr("Undo"), () => Mixes.restore(removed))
    }

    MixImportSheet { id: importSheet }

    // ---- all playlists ----
    ListView {
        id: mixes
        anchors.fill: parent
        visible: page.mix === null
        clip: true
        spacing: 2
        model: Mixes.playlists
        ScrollBar.vertical: ScrollBar {}
        header: ColumnLayout {   // part of the list, so it scrolls away on small screens
            width: ListView.view.width
            spacing: Theme.spacing
            RowLayout {
                Layout.fillWidth: true
                TField { id: newName; Layout.fillWidth: true; placeholderText: qsTr("New playlist"); inputMethodHints: Qt.ImhNone; onAccepted: if (text.trim().length) make.clicked() }
                TButton { id: make; text: qsTr("Create"); enabled: newName.text.trim().length > 0; onClicked: { page.openId = Mixes.create(newName.text); newName.text = "" } }
            }
            TButton { iconName: "download"; text: qsTr("Import from Spotify…"); onClicked: importSheet.open() }
            Text { visible: MixImport.status.length > 0; Layout.fillWidth: true; text: MixImport.status; color: Theme.textMuted; wrapMode: Text.Wrap }
            Item { Layout.preferredHeight: 1 }
        }
        delegate: ItemDelegate {
            id: row
            required property var modelData
            width: ListView.view.width
            onClicked: page.openId = modelData.id
            contentItem: RowLayout {
                spacing: Theme.spacing
                Cover { Layout.preferredWidth: 44; Layout.preferredHeight: 44; source: row.modelData.cover; fallbackText: row.modelData.name }
                Text { Layout.fillWidth: true; text: row.modelData.name; color: Theme.text; elide: Text.ElideRight }
                Text { text: qsTr("%1 songs").arg(row.modelData.count); color: Theme.textMuted }
            }
            background: Rectangle { radius: Theme.radiusSmall; color: row.hovered ? Theme.surfaceAlt : "transparent" }
        }
        StateView {
            anchors.fill: parent
            mode: mixes.count === 0 ? "empty" : ""
            text: qsTr("Playlists here can mix songs from your music server and YouTube. Create one, then right-click or long-press a song and pick Add to playlist.")
        }
    }

    // ---- one playlist ----
    ListView {
        id: list
        anchors.fill: parent
        visible: page.mix !== null
        clip: true
        spacing: 2
        model: page.songs
        ScrollBar.vertical: ScrollBar {}
        header: ColumnLayout {   // part of the list, so it scrolls away on small screens
            width: ListView.view.width
            spacing: Theme.spacing
            RowLayout {
                Layout.fillWidth: true
                IconButton { iconName: "arrow-left"; tip: qsTr("Back"); Accessible.name: qsTr("Back"); onClicked: page.openId = "" }
                TField {   // the name is edited in place
                    Layout.fillWidth: true
                    inputMethodHints: Qt.ImhNone
                    Accessible.name: qsTr("Playlist name")
                    property string saved: page.mix ? page.mix.name : ""
                    onSavedChanged: { text = saved; cursorPosition = 0 }
                    onEditingFinished: { if (page.mix && text.trim().length) Mixes.rename(page.openId, text); else text = saved }
                }
                IconButton { iconName: "trash-2"; tip: qsTr("Delete playlist"); Accessible.name: qsTr("Delete playlist"); onClicked: page.removeMix() }
            }
            Flow {
                Layout.fillWidth: true
                spacing: Theme.spacing
                TButton { iconName: "play"; text: qsTr("Play"); primary: true; enabled: page.playable.length > 0; onClicked: App.playList(page.playable, 0) }
                TButton { iconName: "shuffle"; text: qsTr("Shuffle"); enabled: page.playable.length > 1; onClicked: App.playList(page.playable, Math.floor(Math.random() * page.playable.length), true) }
                KeepOfflineButton { visible: Navidrome.signedIn; kind: "mix"; listId: page.openId; title: page.mix ? page.mix.name : "" }   // its YouTube songs stay online
                TButton {
                    visible: page.mix !== null && page.mix.wanted > 0 && !MixImport.busy
                    text: page.mix ? qsTr("Find %1 missing").arg(page.mix.wanted) : ""
                    onClicked: MixImport.find(page.openId)
                }
                TButton { visible: MixImport.busy; text: qsTr("Stop finding"); onClicked: MixImport.stop() }
            }
            Text { visible: MixImport.status.length > 0; Layout.fillWidth: true; text: MixImport.status; color: Theme.textMuted; wrapMode: Text.Wrap }
            Item { Layout.preferredHeight: 1 }
        }
        delegate: ItemDelegate {
            id: song
            required property var modelData
            required property int index
            readonly property bool wanted: modelData.wanted
            readonly property string from: wanted ? qsTr("not found yet") : modelData.itemId.startsWith("yt:") ? qsTr("YouTube") : qsTr("My music")
            width: ListView.view.width
            onClicked: if (!wanted) page.play(modelData.itemId)
            onPressAndHold: if (!wanted) Nav.menu(modelData)   // same menu as right-click (law A3)
            TapHandler { acceptedButtons: Qt.RightButton; onTapped: if (!song.wanted) Nav.menu(song.modelData) }
            contentItem: RowLayout {
                spacing: Theme.spacing * 0.6
                Cover { Layout.preferredWidth: 44; Layout.preferredHeight: 44; source: song.modelData.cover; fallbackText: song.modelData.title; opacity: song.wanted ? 0.5 : 1 }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text { Layout.fillWidth: true; text: song.modelData.title; color: song.wanted ? Theme.textMuted : Player.itemId === song.modelData.itemId ? Theme.accent : Theme.text; elide: Text.ElideRight }
                    Text { Layout.fillWidth: true; text: song.from + (song.modelData.author ? " · " + song.modelData.author : ""); color: Theme.textMuted; elide: Text.ElideRight }
                }
                LikeButton { itemId: song.modelData.itemId }
                IconButton { visible: song.index > 0; iconName: "arrow-up"; tip: qsTr("Move up"); Accessible.name: qsTr("Move up"); onClicked: page.edit(() => Mixes.move(page.openId, song.index, song.index - 1)) }
                IconButton { iconName: "x"; tip: qsTr("Remove from playlist"); Accessible.name: qsTr("Remove from playlist"); onClicked: page.removeSong(song.modelData, song.index) }
            }
            background: Rectangle { radius: Theme.radiusSmall; color: song.hovered ? Theme.surfaceAlt : "transparent" }
        }
        StateView {
            anchors.fill: parent
            mode: list.count === 0 ? "empty" : ""
            text: qsTr("No songs yet. Right-click or long-press a song in My music or YouTube and pick Add to playlist.")
        }
    }
}
