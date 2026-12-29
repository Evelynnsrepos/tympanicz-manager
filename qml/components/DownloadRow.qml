// DownloadRow: one item stored on this device, for a ListView over downloads (DownloadsPage, MakePage):
// cover, title (a book: press it for its chapters), how far you are, which parts are here, size, play (or read) and remove.
import QtQuick
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: row
    required property var modelData
    property bool compact: false        // phones: Remove is an icon
    // Seconds; pendingCount is read so this updates with every saved position.
    readonly property real place: Sync.pendingCount >= 0 ? Sync.resumeTime(Downloads.serverId(modelData.itemId) || modelData.itemId, modelData.episodeId || "") : 0
    width: ListView.view.width
    height: 72
    radius: Theme.radiusSmall
    color: Theme.surface
    border.color: Theme.border
    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing * 1.5
        Cover { Layout.preferredWidth: 56; Layout.preferredHeight: 56; source: modelData.cover || ""; fallbackText: modelData.title }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            readonly property bool book: modelData.mediaType === "book" && modelData.tracks.length > 0
            TapHandler { enabled: parent.book; onTapped: Nav.openItem(Downloads.serverId(modelData.itemId) || modelData.itemId) }
            HoverHandler { enabled: parent.book; cursorShape: Qt.PointingHandCursor }
            Text { Layout.fillWidth: true; text: modelData.title; color: Theme.text; elide: Text.ElideRight }
            Text {
                Layout.fillWidth: true
                text: (place > 0 ? qsTr("%1 of %2").arg(App.formatTime(place)).arg(App.formatTime(modelData.duration || 0)) + " · " : "")
                      + (modelData.parts ? modelData.parts.map(p => App.formatTime(p[0]) + " – " + App.formatTime(p[1])).join(", ") + " · " : "")
                      + (modelData.author ? modelData.author + " · " : "") + (modelData.size / 1048576).toFixed(0) + " MB"
                color: Theme.textMuted
                elide: Text.ElideRight
            }
        }
        IconButton {
            visible: !!modelData.ebook
            iconName: "book-open"; tip: qsTr("Read"); Accessible.name: tip
            onClicked: Reader.openItem(modelData.itemId, modelData.title, modelData.ebook)
        }
        IconButton { visible: !modelData.ebook || modelData.tracks.length > 0; iconName: "play"; tip: qsTr("Play"); onClicked: App.playItem(modelData.itemId, modelData.episodeId || "") }
        TButton { visible: !row.compact; text: qsTr("Remove"); onClicked: Downloads.remove(modelData.itemId, modelData.episodeId || "") }
        IconButton { visible: row.compact; iconName: "x"; tip: qsTr("Remove"); onClicked: Downloads.remove(modelData.itemId, modelData.episodeId || "") }
    }
}
