// DownloadsPage: what is on this device (the offline home): the download queue with progress, then
// the downloaded items with how far you are, on PageScaffold with the storage used as its subtitle.
// Also the door for making an audiobook from a PDF or text file on this device.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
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
            text: qsTr("Make an audiobook from a file…")
            onClicked: AudiobookMaker.busy ? audiobookDialog.open() : fileDialog.open()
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
            delegate: Rectangle {
                required property var modelData
                // Seconds; pendingCount is read so this updates with every saved position.
                readonly property real place: Sync.pendingCount >= 0 ? Sync.resumeTime(modelData.itemId, modelData.episodeId || "") : 0
                width: ListView.view.width
                height: 72
                radius: Theme.radiusSmall
                color: Theme.surface
                border.color: Theme.border
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.spacing
                    spacing: Theme.spacing * 1.5
                    Cover { Layout.preferredWidth: 56; Layout.preferredHeight: 56; source: modelData.cover; fallbackText: modelData.title }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text { Layout.fillWidth: true; text: modelData.title; color: Theme.text; elide: Text.ElideRight }
                        Text {
                            Layout.fillWidth: true
                            text: (place > 0 ? qsTr("%1 of %2").arg(App.formatTime(place)).arg(App.formatTime(modelData.duration || 0)) + " · " : "")
                                  + modelData.author + " · " + (modelData.size / 1048576).toFixed(0) + " MB"
                            color: Theme.textMuted
                            elide: Text.ElideRight
                        }
                    }
                    IconButton { iconName: "play"; tip: qsTr("Play"); onClicked: App.playItem(modelData.itemId, modelData.episodeId || "") }
                    TButton { visible: !page.compact; text: qsTr("Remove"); onClicked: Downloads.remove(modelData.itemId, modelData.episodeId || "") }
                    IconButton { visible: page.compact; iconName: "x"; tip: qsTr("Remove"); onClicked: Downloads.remove(modelData.itemId, modelData.episodeId || "") }
                }
            }
        }
    }
    StateView {
        anchors.fill: parent
        mode: Downloads.downloads.length === 0 && Downloads.queue.length === 0 ? "empty" : ""
        text: qsTr("Nothing downloaded yet. Open a book and press Download to listen offline.")
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Choose a PDF or text file")
        nameFilters: [qsTr("Books (*.pdf *.txt)")]
        onAccepted: {
            const file = selectedFile.toString()
            audiobookDialog.book = { file: file, title: decodeURIComponent(file.split("/").pop()) }
            audiobookDialog.open()
        }
    }
    AudiobookDialog { id: audiobookDialog }
}
