// SongRow: one song of a music server list: cover, title, like, queue and download buttons, item menu.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

ItemDelegate {
    id: row
    required property var modelData
    required property int index
    property var songs: []        // the list it is in: a click plays from here on
    property bool compact: false
    // Downloads.count in the binding re-checks when a download finishes.
    property bool saved: Downloads.count >= 0 && Downloads.isDownloaded(modelData.itemId)
    width: ListView.view ? ListView.view.width : implicitWidth
    onClicked: App.playList(row.songs, index)
    onPressAndHold: Nav.menu(row.modelData)   // same menu as right-click (law A3)
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: Nav.menu(row.modelData) }
    contentItem: RowLayout {
        spacing: Theme.spacing
        Cover { Layout.preferredWidth: 44; Layout.preferredHeight: 44; source: row.modelData.cover; fallbackText: row.modelData.title }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { Layout.fillWidth: true; text: row.modelData.title; color: Player.itemId === row.modelData.itemId ? Theme.accent : Theme.text; elide: Text.ElideRight }
            Text { Layout.fillWidth: true; text: row.modelData.author + " · " + App.formatTime(row.modelData.duration); color: Theme.textMuted; elide: Text.ElideRight }
        }
        LikeButton { itemId: row.modelData.itemId }
        IconButton { visible: !row.compact; iconName: "list-end"; tip: qsTr("Play next"); onClicked: App.playNext(row.modelData) }
        IconButton { visible: !row.compact; iconName: "plus"; tip: qsTr("Add to queue"); onClicked: App.addToQueue(row.modelData) }
        IconButton {
            iconName: row.saved ? "check" : "download"
            tip: row.saved ? qsTr("Downloaded (tap to remove)") : qsTr("Download for offline")
            onClicked: row.saved ? Downloads.remove(row.modelData.itemId) : App.downloadSongs([row.modelData])
        }
    }
    background: Rectangle { radius: Theme.radiusSmall; color: row.hovered ? Theme.surfaceAlt : "transparent" }
}
