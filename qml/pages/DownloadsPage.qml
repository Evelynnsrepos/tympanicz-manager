// DownloadsPage: what is on this device (the offline home): the download queue with progress, the
// music lists kept offline, then the downloaded items with how far you are, on PageScaffold with the storage used as its subtitle.
// Making an audiobook has its own page (MakePage); a button here leads to it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

PageScaffold {
    id: page
    signal openItem(string itemId)
    readonly property var queue: Downloads.queue
    readonly property var items: Downloads.downloads.filter(d => d.pinned !== false && !(d.chapterCount && !(d.tracks || []).length))   // without the songs of kept lists, and books without a chapter yet
    title: qsTr("Downloads")
    subtitle: qsTr("%1 used").arg((Downloads.bytesUsed / 1048576).toFixed(0) + " MB")
              + (Downloads.storageLimitMb > 0 ? " / " + Downloads.storageLimitMb + " MB" : "")
    toolbar: Row {
        TButton {
            iconName: "plus"
            text: qsTr("Make an audiobook…")
            onClicked: Nav.go("make")
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: Theme.spacing
            model: page.items
            header: ColumnLayout {   // scrolls along: there can be many lists
                width: ListView.view.width
                spacing: Theme.spacing
                RowLayout {
                    visible: page.queue.length > 0
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: Downloads.waiting ? qsTr("Waiting for the connection. This goes on by itself.")
                            : page.queue.length > 4 ? qsTr("%1 more waiting").arg(page.queue.length - 4) : qsTr("Downloading")
                        color: Theme.textMuted
                        wrapMode: Text.Wrap
                    }
                    TButton { visible: page.queue.length > 1; text: qsTr("Cancel all"); onClicked: Downloads.cancelAll() }
                }
                Repeater {
                    model: page.queue.slice(0, 4)   // a playlist can be hundreds of songs
                    RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Text { text: modelData.title || modelData.itemId; color: Theme.text; Layout.fillWidth: true; Layout.preferredWidth: 2; elide: Text.ElideRight }
                        TProgress { Layout.fillWidth: true; Layout.preferredWidth: 1; value: modelData.active ? Downloads.activeProgress : 0 }
                        IconButton { iconName: "x"; tip: qsTr("Cancel"); Accessible.name: tip; onClicked: Downloads.cancel(modelData.itemId, modelData.episodeId) }
                    }
                }
                Repeater {   // music kept offline: one line per list, its songs are under Music
                    model: Offline.lists
                    RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        Icon { name: "music"; color: Theme.accent }
                        Text { Layout.fillWidth: true; text: modelData.title; color: Theme.text; elide: Text.ElideRight }
                        Text { text: qsTr("%1 of %2 songs").arg(modelData.saved).arg(modelData.count); color: Theme.textMuted }
                        IconButton { iconName: "x"; tip: qsTr("Don't keep offline"); Accessible.name: tip; onClicked: Offline.drop(modelData.kind, modelData.id) }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: AudiobookMaker.busy
                    Text { text: AudiobookMaker.status; color: Theme.text; Layout.fillWidth: true; Layout.preferredWidth: 2; elide: Text.ElideRight }
                    TProgress { Layout.fillWidth: true; Layout.preferredWidth: 1; value: AudiobookMaker.progress }
                    TButton { text: AudiobookMaker.making >= 0 ? qsTr("Stop") : qsTr("Cancel"); onClicked: AudiobookMaker.cancel() }
                }
                Item { visible: page.items.length > 0; Layout.preferredHeight: 1 }
            }
            delegate: DownloadRow { compact: page.compact }
        }
    }
    StateView {
        anchors.fill: parent
        mode: page.items.length === 0 && page.queue.length === 0 && Offline.lists.length === 0 ? "empty" : ""
        text: qsTr("Nothing downloaded yet. Open a book and press Download to listen offline.")
    }
}
