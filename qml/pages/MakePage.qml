// MakePage: make an audiobook. Choose a PDF or text file on this device (AudiobookDialog asks for the voice),
// follow the one being made here and those that another device makes, play the ones made before, give them a cover, choose which of
// their chapters are made, stop and go on, and choose whether they go on Audiobookshelf. (They are also in Downloads.)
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

    flickable: books

    ListView {
        id: books
        anchors.fill: parent
        clip: true
        spacing: Theme.spacing
        model: page.made
        delegate: MadeBookRow {
            compact: page.compact
            onChaptersRequested: itemId => chaptersSheet.show(itemId)
            onCoverFileRequested: itemId => { coverDialog.itemId = itemId; coverDialog.open() }
        }
        // Part of the list, so it scrolls away on small screens.
        header: ColumnLayout {
            width: ListView.view.width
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
                text: qsTr("The introduction and the first chapter are made right away, the next ones when you get close to them. Or choose the chapters yourself. For an ebook from your library, open it and choose Make audiobook there.")
            }
            Repeater {
                model: MakeElsewhere.jobs
                MakeJobRow { Layout.fillWidth: true }
            }
            TProgress { Layout.fillWidth: true; visible: AudiobookMaker.busy; value: AudiobookMaker.progress }
            RowLayout {
                Layout.fillWidth: true
                visible: AudiobookMaker.status.length > 0
                VoiceStatus { Layout.fillWidth: true; text: AudiobookMaker.status; color: Theme.text }
                TButton { visible: AudiobookMaker.waits; primary: true; text: qsTr("Resume"); onClicked: Read4U.resumeBooks() }
                TButton { visible: AudiobookMaker.busy; text: AudiobookMaker.keeps ? qsTr("Stop for now") : qsTr("Cancel"); onClicked: AudiobookMaker.cancel() }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: Shelf.libraries.length > 0
                spacing: Theme.spacing
                TCheckBox {
                    text: qsTr("Put them on Audiobookshelf, each in its own folder")
                    checked: Shelf.enabled
                    onToggled: Shelf.enabled = checked
                }
                TComboBox {
                    visible: Shelf.enabled && Shelf.libraries.length > 1
                    Layout.preferredWidth: page.compact ? 130 : 220
                    model: Shelf.libraries.map(l => l.name)
                    currentIndex: Shelf.libraries.findIndex(l => l.id === Shelf.library)
                    Accessible.name: qsTr("Library for new audiobooks")
                    onActivated: Shelf.library = Shelf.libraries[currentIndex].id
                }
            }
            Text { Layout.fillWidth: true; visible: Shelf.enabled && Shelf.status.length > 0; text: Shelf.status; color: Theme.textMuted; wrapMode: Text.Wrap }
            Text {
                Layout.fillWidth: true
                visible: Ui.phone
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: qsTr("Audiobooks your computer made are in Library, as soon as the computer has put them on Audiobookshelf.")
            }
            TButton { visible: Ui.phone; iconName: "library-big"; text: qsTr("Open Library"); onClicked: Nav.go("library") }
            Heading { Layout.topMargin: Theme.spacing; Layout.bottomMargin: Theme.spacing; level: 3; visible: page.made.length > 0; text: qsTr("Made on this device") }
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
    FileDialog {
        id: coverDialog
        property string itemId
        title: qsTr("Choose a cover")
        nameFilters: [qsTr("Images (*.jpg *.jpeg *.png *.webp *.bmp *.gif)")]
        onAccepted: if (!AudiobookMaker.setCover(itemId, selectedFile)) Nav.toast(qsTr("That image could not be opened."))
    }
    AudiobookDialog { id: audiobookDialog }
    MadeChaptersSheet { id: chaptersSheet }
}
