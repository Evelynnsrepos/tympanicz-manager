// EpisodeRow: one podcast episode in EpisodeList: title, date, length and place, with played, play and
// download buttons and the ⋯ menu; or, for one that is only in the podcast's feed, a button that has the
// server fetch it. Pressing the title shows its notes (docs/ui/FLOWS.md F9).
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: row
    required property var modelData
    required property string itemId
    property var entry: ({})          // for the queue and the menu
    property bool inFeed: false
    property bool downloaded: false
    property bool queued: false
    property bool notes: false
    signal played()

    // pendingCount and count are read so these update with every saved place and download.
    readonly property var place: Sync.pendingCount >= 0 && !inFeed ? Sync.place(itemId, modelData.id) : ({})
    readonly property bool finished: place.isFinished === true
    readonly property bool fetching: inFeed && Podcasts.fetching.indexOf(modelData.url) >= 0
    spacing: Theme.spacing * 0.5

    RowLayout {
        Layout.fillWidth: true
        spacing: 0
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(Ui.touchMin, names.implicitHeight)
            Column {
                id: names
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                Text { width: parent.width; text: row.modelData.title; color: row.finished ? Theme.textMuted : Theme.text; elide: Text.ElideRight }
                Text {
                    width: parent.width
                    text: [row.modelData.published ? Qt.formatDate(new Date(row.modelData.published), "d MMM yyyy") : "",
                           row.finished ? qsTr("Played")
                           : row.place.currentTime > 0 ? qsTr("%1 of %2").arg(App.formatTime(row.place.currentTime)).arg(App.formatTime(row.modelData.duration || 0))
                           : row.modelData.duration > 0 ? App.formatTime(row.modelData.duration) : ""].filter(s => s).join(" · ")
                    color: Theme.textMuted
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSize * 0.85
                }
            }
            MouseArea { anchors.fill: parent; onClicked: row.notes = !row.notes; Accessible.role: Accessible.Button; Accessible.name: qsTr("Notes for %1").arg(row.modelData.title) }
        }
        IconButton {
            visible: !row.inFeed
            iconName: "check"
            active: row.finished
            tip: row.finished ? qsTr("Mark as not played") : qsTr("Mark as played")
            Accessible.name: tip
            onClicked: App.setFinished(row.entry, !row.finished)
        }
        IconButton { visible: !row.inFeed; iconName: "play"; tip: qsTr("Play"); Accessible.name: tip; onClicked: { App.playItem(row.itemId, row.modelData.id); row.played() } }
        IconButton {
            visible: !row.inFeed
            iconName: row.downloaded ? "x" : "download"
            tip: row.downloaded ? qsTr("Remove download") : qsTr("Download")
            Accessible.name: tip
            enabled: !row.queued
            active: enabled
            onClicked: row.downloaded ? Downloads.remove(row.itemId, row.modelData.id) : Downloads.download(row.itemId, row.modelData.id, row.modelData.title)
        }
        IconButton { visible: !row.inFeed; iconName: "ellipsis"; tip: qsTr("More"); Accessible.name: tip; onClicked: Nav.menu(row.entry) }
        TButton {
            visible: row.inFeed
            enabled: !row.fetching
            text: row.fetching ? qsTr("Fetching…") : qsTr("Get")
            onClicked: Podcasts.fetchEpisode(row.itemId, row.modelData)
        }
    }
    Text {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.spacing
        visible: row.notes
        text: row.modelData.description || qsTr("No notes for this episode.")
        textFormat: Text.StyledText
        color: Theme.textMuted
        linkColor: Theme.accent
        wrapMode: Text.Wrap
        onLinkActivated: (link) => { if (/^https?:/i.test(link)) Qt.openUrlExternally(link) }
    }
}
