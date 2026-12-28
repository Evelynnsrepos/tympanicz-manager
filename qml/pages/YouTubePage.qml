// YouTubePage: Music › YouTube: search YouTube (through your Invidious instance) and play, queue or
// shuffle results. The instance is set in Settings › Connections (or the inline card here).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    readonly property Flickable view: results   // MusicPage scrolls its header with it

    ListView {
        id: results
        anchors.fill: parent
        clip: true
        spacing: 2
        model: YouTube.results
        ScrollBar.vertical: ScrollBar {}
        header: ColumnLayout {   // part of the list, so it scrolls away on small screens
            width: ListView.view.width
            spacing: Theme.spacing
            // Not configured: the same card as Settings › Connections.
            YouTubeConnect { visible: YouTube.instance.length === 0; Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true
                TField { id: query; Layout.fillWidth: true; placeholderText: qsTr("Search songs, artists, albums"); onAccepted: YouTube.search(text) }
                TButton { text: qsTr("Search"); primary: true; enabled: query.text.length > 0 && !YouTube.busy; onClicked: YouTube.search(query.text) }
                TButton {
                    iconName: "play"; text: qsTr("Play all")
                    enabled: YouTube.results.length > 0
                    onClicked: App.playList(YouTube.results, 0)
                }
            }
            Text { visible: YouTube.error.length > 0; text: YouTube.error; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }
            BusyIndicator { visible: YouTube.busy; running: visible; Layout.alignment: Qt.AlignHCenter }
            Item { Layout.preferredHeight: 1 }
        }
        delegate: ItemDelegate {
            id: row
            required property var modelData
            required property int index
            width: ListView.view.width
            onClicked: App.playList(YouTube.results, index)
            onPressAndHold: Nav.menu(row.modelData)   // same menu as right-click (law A3)
            TapHandler { acceptedButtons: Qt.RightButton; onTapped: Nav.menu(row.modelData) }
            contentItem: RowLayout {
                spacing: Theme.spacing
                Cover { Layout.preferredWidth: 72; Layout.preferredHeight: 40; source: row.modelData.cover; fallbackText: row.modelData.title }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text { Layout.fillWidth: true; text: row.modelData.title; color: Theme.text; elide: Text.ElideRight }
                    Text { Layout.fillWidth: true; text: row.modelData.author + " · " + App.formatTime(row.modelData.duration); color: Theme.textMuted; elide: Text.ElideRight }
                }
                IconButton { iconName: "list-end"; tip: qsTr("Play next"); onClicked: App.playNext(row.modelData) }
                IconButton { iconName: "plus"; tip: qsTr("Add to queue"); onClicked: App.addToQueue(row.modelData) }
            }
            background: Rectangle { radius: Theme.radiusSmall; color: row.hovered ? Theme.surfaceAlt : "transparent" }
        }
    }
}
