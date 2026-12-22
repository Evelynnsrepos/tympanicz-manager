// MixImportSheet: brings playlists over from Spotify's "Download your data" file: how to get the
// file, choose it, pick playlists. The songs are then found in your music server or on YouTube.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

TaskSheet {
    id: sheet
    title: qsTr("Import from Spotify")

    ColumnLayout {
        width: parent.width
        spacing: Theme.spacing
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("On Spotify's privacy page, ask for your account data. Spotify emails you a zip after a few days. Tympanicz reads the song names from it and plays each song from your music server, or from YouTube when you don't have it.")
        }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton { text: qsTr("Open privacy page"); onClicked: Qt.openUrlExternally("https://www.spotify.com/account/privacy/") }
            TButton { text: qsTr("Choose file…"); primary: MixImport.playlists.length === 0; onClicked: file.open() }
        }
        Text { visible: MixImport.error.length > 0; Layout.fillWidth: true; text: MixImport.error; color: Theme.text; wrapMode: Text.Wrap }
        ListView {
            visible: count > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, Ui.windowHeight * 0.35)
            clip: true
            model: MixImport.playlists
            ScrollBar.vertical: ScrollBar {}
            delegate: RowLayout {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width
                height: Ui.touchMin * 1.2
                Text { Layout.fillWidth: true; text: row.modelData.name; color: Theme.text; elide: Text.ElideRight }
                Text { text: qsTr("%1 songs").arg(row.modelData.count); color: Theme.textMuted }
                IconButton {
                    iconName: row.modelData.added ? "check" : "plus"
                    enabled: !row.modelData.added
                    tip: row.modelData.added ? qsTr("Imported") : qsTr("Import")
                    Accessible.name: tip
                    onClicked: MixImport.add(row.index)
                }
            }
        }
        RowLayout {
            visible: MixImport.playlists.length > 0
            Layout.fillWidth: true
            Text { Layout.fillWidth: true; text: MixImport.status; color: Theme.textMuted; wrapMode: Text.Wrap }
            TButton { text: qsTr("Import all"); primary: true; enabled: MixImport.playlists.some(p => !p.added); onClicked: MixImport.addAll() }
        }
    }

    FileDialog {
        id: file
        title: qsTr("Your Spotify data")
        nameFilters: [qsTr("Spotify data (*.zip *.json)"), qsTr("All files (*)")]
        onAccepted: MixImport.open(selectedFile)
    }
}
