// MakePage: make an audiobook. Choose a PDF or text file on this device (AudiobookDialog asks for the voice),
// follow the one being made, and play the ones made before (they are also in Downloads).
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

PageScaffold {
    id: page
    title: qsTr("Create")
    subtitle: qsTr("Make an audiobook")
    readonly property var made: Downloads.downloads.filter(d => d.itemId.startsWith("tts_"))   // AudiobookMaker's ids

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        TButton {
            primary: true
            iconName: "plus"
            enabled: !AudiobookMaker.busy
            text: qsTr("Choose a PDF or text file…")
            onClicked: fileDialog.open()
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("A voice reads it to you, with chapters, and your place is kept. For an ebook from your library, open it and choose Make audiobook there.")
        }
        ProgressBar { Layout.fillWidth: true; visible: AudiobookMaker.busy; value: AudiobookMaker.progress }
        RowLayout {
            Layout.fillWidth: true
            visible: AudiobookMaker.status.length > 0
            Text { Layout.fillWidth: true; text: AudiobookMaker.status; color: Theme.text; wrapMode: Text.Wrap }
            TButton { visible: AudiobookMaker.busy; text: qsTr("Cancel"); onClicked: AudiobookMaker.cancel() }
        }
        Heading { Layout.topMargin: Theme.spacing; level: 3; visible: page.made.length > 0; text: qsTr("Made on this device") }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: Theme.spacing
            model: page.made
            delegate: DownloadRow { compact: page.compact }
        }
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
