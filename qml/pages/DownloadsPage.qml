// DownloadsPage: what is on this device (the offline home): the download queue with progress, then
// the downloaded items with how far you are, on PageScaffold with the storage used as its subtitle.
// Making an audiobook has its own page (MakePage); a button here leads to it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

PageScaffold {
    id: page
    signal openItem(string itemId)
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

        Repeater {
            model: Downloads.queue
            RowLayout {
                required property var modelData
                Layout.fillWidth: true
                Text { text: modelData.title || modelData.itemId; color: Theme.text; Layout.preferredWidth: 260; elide: Text.ElideRight }
                ProgressBar { Layout.fillWidth: true; value: modelData.active ? Downloads.activeProgress : 0; indeterminate: !modelData.active }
                TButton { text: qsTr("Cancel"); onClicked: Downloads.cancel(modelData.itemId, modelData.episodeId) }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: AudiobookMaker.busy
            Text { text: AudiobookMaker.status; color: Theme.text; Layout.fillWidth: true; Layout.preferredWidth: 2; elide: Text.ElideRight }
            ProgressBar { Layout.fillWidth: true; Layout.preferredWidth: 1; value: AudiobookMaker.progress }
            TButton { text: qsTr("Cancel"); onClicked: AudiobookMaker.cancel() }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: Theme.spacing
            model: Downloads.downloads
            delegate: DownloadRow { compact: page.compact }
        }
    }
    StateView {
        anchors.fill: parent
        mode: Downloads.downloads.length === 0 && Downloads.queue.length === 0 ? "empty" : ""
        text: qsTr("Nothing downloaded yet. Open a book and press Download to listen offline.")
    }
}
