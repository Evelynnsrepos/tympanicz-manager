// MakePage: make an audiobook. Choose a PDF, EPUB, Word or text file on this device, or a folder whose books are then
// listed here (BookFolder; not on phones). AudiobookDialog asks for the voice. Also
// follow the one being made here and those that another device makes, play the ones made before, give them a cover, choose which of
// their chapters are made, stop and go on, and choose whether they go on Audiobookshelf. (They are also in Downloads.)
// Below them what the user's other devices make, and the books in their folders (SharedBooks).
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

    readonly property var found: Ui.phone ? [] : BookFolder.books
    // A book that was asked for from here is among the jobs until it is done.
    readonly property var shared: SharedBooks.books.filter(b => !MakeElsewhere.jobs.some(j => j.canStop && "tts_" + j.itemId === b.id)).map(b => Object.assign({ shared: true }, b))
    function begin(file, title) {
        audiobookDialog.book = { file: file, title: title }
        audiobookDialog.open()
    }
    flickable: books

    ListView {
        id: books
        anchors.fill: parent
        clip: true
        spacing: Theme.spacing
        model: page.made.concat(page.found, page.shared, SharedBooks.found)
        delegate: Loader {
            required property var modelData
            required property int index
            width: ListView.view.width
            sourceComponent: modelData.shared ? sharedRow : modelData.device ? theirsRow : modelData.file ? foundRow : madeRow
        }
        Component {
            id: madeRow
            MadeBookRow {
                modelData: parent.modelData
                compact: page.compact
                onChaptersRequested: itemId => chaptersSheet.show(itemId)
                onCoverFileRequested: itemId => { coverDialog.itemId = itemId; coverDialog.open() }
            }
        }
        Component {
            id: foundRow
            ColumnLayout {
                id: found
                readonly property var book: parent.modelData
                readonly property bool first: parent.index === page.made.length
                spacing: Theme.spacing
                Heading { Layout.fillWidth: true; Layout.topMargin: Theme.spacing; level: 3; visible: found.first; text: qsTr("In your book folder") }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    Text { Layout.fillWidth: true; text: found.book.title; color: Theme.text; elide: Text.ElideRight }
                    Text { text: found.book.format.toUpperCase(); color: Theme.textMuted }
                    TButton {
                        text: qsTr("Make audiobook…")
                        Accessible.name: text + " " + found.book.title
                        onClicked: page.begin(found.book.file, found.book.title)
                    }
                }
            }
        }
        Component {
            id: sharedRow
            ColumnLayout {
                id: shared
                readonly property var book: parent.modelData
                readonly property bool first: parent.index === page.made.length + page.found.length
                spacing: Theme.spacing
                Heading { Layout.fillWidth: true; Layout.topMargin: Theme.spacing; level: 3; visible: shared.first; text: qsTr("Made on your other devices") }
                SharedBookRow { Layout.fillWidth: true; modelData: shared.book; compact: page.compact; onChaptersRequested: itemId => sharedSheet.show(itemId) }
            }
        }
        Component {
            id: theirsRow
            ColumnLayout {
                id: theirs
                readonly property var book: parent.modelData
                readonly property bool first: parent.index === page.made.length + page.found.length + page.shared.length
                spacing: Theme.spacing
                Heading { Layout.fillWidth: true; Layout.topMargin: Theme.spacing; level: 3; visible: theirs.first; text: qsTr("In the book folder of your computer") }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    Text { Layout.fillWidth: true; text: theirs.book.title; color: Theme.text; elide: Text.ElideRight }
                    Text { text: theirs.book.format.toUpperCase(); color: Theme.textMuted }
                    TButton {
                        visible: theirs.book.takes
                        enabled: !theirs.book.asked
                        text: theirs.book.asked ? qsTr("Asked for") : qsTr("Make audiobook")
                        Accessible.name: text + " " + theirs.book.title
                        onClicked: SharedBooks.makeFound(theirs.book.device, theirs.book.id)
                    }
                }
            }
        }
        // Part of the list, so it scrolls away on small screens.
        header: ColumnLayout {
            width: ListView.view.width
            spacing: Theme.spacing

            Flow {
                Layout.fillWidth: true
                spacing: Theme.spacing
                TButton {
                    primary: true
                    iconName: "plus"
                    enabled: !AudiobookMaker.busy
                    text: qsTr("Choose a book file…")
                    onClicked: fileDialog.open()
                }
                TButton {
                    visible: !Ui.phone
                    iconName: "folder"
                    text: BookFolder.folder ? qsTr("Change the book folder…") : qsTr("Choose a book folder…")
                    onClicked: folderDialog.open()
                }
                TButton { visible: !Ui.phone && BookFolder.folder.length > 0; text: qsTr("Forget the folder"); onClicked: BookFolder.choose("") }
            }
            Text {
                Layout.fillWidth: true
                visible: !Ui.phone
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: BookFolder.folder ? qsTr("Books in %1 without an audiobook: %2. New files show up by themselves.").arg(BookFolder.folder).arg(page.found.length)
                                        : qsTr("Every PDF, EPUB, Word and text file in your book folder shows up here, ready to be made into an audiobook.")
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
                visible: Ui.phone && page.shared.length === 0
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: qsTr("Audiobooks your computer made are in Library, as soon as the computer has put them on Audiobookshelf.")
            }
            TButton { visible: Ui.phone && page.shared.length === 0; iconName: "library-big"; text: qsTr("Open Library"); onClicked: Nav.go("library") }
            Heading { Layout.topMargin: Theme.spacing; Layout.bottomMargin: Theme.spacing; level: 3; visible: page.made.length > 0; text: qsTr("Made on this device") }
        }
    }

    FileDialog {
        id: fileDialog
        title: qsTr("Choose a book file")
        nameFilters: [qsTr("Books (*.pdf *.epub *.docx *.txt)")]
        onAccepted: {
            const file = selectedFile.toString()
            page.begin(file, decodeURIComponent(file.split("/").pop()))
        }
    }
    FolderDialog {
        id: folderDialog
        title: qsTr("Choose a book folder")
        onAccepted: BookFolder.choose(selectedFolder)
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
    SharedChaptersSheet { id: sharedSheet }
}
