// DownloadsPage: active download queue with progress, downloaded items, storage settings.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    signal openItem(string itemId)

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        Text { text: qsTr("Downloads"); color: Theme.text; font.pixelSize: Theme.fontSize * 1.5; font.bold: true }
        Text {
            text: qsTr("%1 used").arg((Downloads.bytesUsed / 1048576).toFixed(0) + " MB")
                  + (Downloads.storageLimitMb > 0 ? " / " + Downloads.storageLimitMb + " MB" : "")
            color: Theme.textMuted
        }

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

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: Theme.spacing
            model: Downloads.downloads
            delegate: Rectangle {
                required property var modelData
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
                            text: modelData.author + " · " + (modelData.size / 1048576).toFixed(0) + " MB"
                            color: Theme.textMuted
                            elide: Text.ElideRight
                        }
                    }
                    IconButton { glyph: "▶"; tip: qsTr("Play"); onClicked: App.playItem(modelData.itemId, modelData.episodeId || "") }
                    TButton { text: qsTr("Remove"); onClicked: Downloads.remove(modelData.itemId, modelData.episodeId || "") }
                }
            }
        }
        Text {
            visible: Downloads.downloads.length === 0 && Downloads.queue.length === 0
            text: qsTr("Nothing downloaded yet. Open a book and press Download to listen offline.")
            color: Theme.textMuted
        }
    }
}
