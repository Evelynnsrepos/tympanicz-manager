// AddFilesSheet: what was dropped on the window (AddFiles), one row per book or album: whether it is an audiobook
// or music, title and author, which library it goes to, and how far the upload is. Closing it leaves uploads running.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

TaskSheet {
    id: sheet
    title: qsTr("Add files")
    signal chooseRequested()
    onClosed: AddFiles.closed()

    readonly property bool books: AddFiles.kinds.includes("audiobook")
    readonly property bool ebooks: AddFiles.kinds.includes("ebook")
    readonly property bool songs: AddFiles.kinds.includes("music")

    function sizeText(bytes) {
        return bytes >= 1e9 ? qsTr("%1 GB").arg((bytes / 1e9).toFixed(1)) : qsTr("%1 MB").arg(Math.max(0.1, bytes / 1e6).toFixed(bytes < 1e7 ? 1 : 0))
    }

    component LibraryRow: RowLayout {
        id: libraryRow
        property string kind
        property string label
        property string current
        Layout.fillWidth: true
        spacing: Theme.spacing
        Text { Layout.fillWidth: true; text: libraryRow.label; color: Theme.textMuted; wrapMode: Text.Wrap }
        TComboBox {
            Layout.preferredWidth: sheet.bottom ? 150 : 240
            enabled: !AddFiles.sending
            model: AddFiles.libraries.map(l => l.name)
            currentIndex: AddFiles.libraries.findIndex(l => l.id === libraryRow.current)
            Accessible.name: libraryRow.label
            onActivated: AddFiles.setLibrary(libraryRow.kind, AddFiles.libraries[currentIndex].id)
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: Theme.spacing

        Text {
            Layout.fillWidth: true
            visible: text.length > 0
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: AddFiles.reading ? qsTr("Reading the files…") : AddFiles.status.length ? AddFiles.status
                : AddFiles.count === 0 ? qsTr("Drag audio files, PDFs, ebooks or whole folders onto the window, or choose files here.") : ""
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, Ui.windowHeight * (sheet.bottom ? 0.6 : 0.55))
            visible: count > 0
            clip: true
            spacing: Theme.spacing
            model: AddFiles
            ScrollBar.vertical: ScrollBar {}
            // In the list, so it scrolls and the Add button below stays in reach on small windows.
            footer: ColumnLayout {
                width: ListView.view.width
                spacing: Theme.spacing
                Item { Layout.preferredHeight: 1 }
                LibraryRow { kind: "audiobook"; label: qsTr("Audiobooks go to"); current: AddFiles.audiobookLibrary; visible: sheet.books && AddFiles.libraries.length > 1 }
                LibraryRow { kind: "ebook"; label: qsTr("Ebooks go to"); current: AddFiles.ebookLibrary; visible: sheet.ebooks && AddFiles.libraries.length > 1 }

                Text {
                    Layout.fillWidth: true
                    visible: (sheet.books || sheet.ebooks) && !AddFiles.booksReady
                    wrapMode: Text.Wrap
                    color: Theme.text
                    text: Abs.loggedIn ? qsTr("Your Audiobookshelf server has no book library, or can't be reached right now.")
                                       : qsTr("Sign in to Audiobookshelf to add audiobooks and ebooks.")
                }
                Text {
                    Layout.fillWidth: true
                    visible: sheet.songs && !AddFiles.musicReady
                    wrapMode: Text.Wrap
                    color: Theme.text
                    text: qsTr("Songs go to your music server through its Get music service. Connect it once:")
                }
                FetchConnect { Layout.fillWidth: true; visible: sheet.songs && !AddFiles.musicReady }
            }
            delegate: Rectangle {
                id: row
                required property int index
                required property string kind
                required property string title
                required property string author
                required property int files
                required property int extras
                required property double size
                required property string sendState
                required property double progress
                required property string error
                readonly property int fileCount: files + (kind === "music" ? 0 : extras)
                readonly property bool fixed: sendState === "waiting" || sendState === "sending" || sendState === "done"
                width: ListView.view.width
                height: body.implicitHeight + Theme.spacing * 2
                radius: Theme.radiusSmall
                color: Theme.surface
                border.color: Theme.border

                ColumnLayout {
                    id: body
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.spacing }
                    spacing: Theme.spacing * 0.6
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spacing
                        Icon { name: row.kind === "music" ? "music" : row.kind === "ebook" ? "book-open" : "book-headphones"; size: 18; color: Theme.accent }
                        TComboBox {
                            visible: row.kind !== "ebook" && !row.fixed
                            Layout.preferredWidth: 150
                            model: [qsTr("Audiobook"), qsTr("Music")]
                            currentIndex: row.kind === "music" ? 1 : 0
                            Accessible.name: qsTr("Add as")
                            onActivated: AddFiles.setKind(row.index, currentIndex === 1 ? "music" : "audiobook")
                        }
                        Text {
                            visible: row.kind === "ebook" || row.fixed
                            text: row.kind === "ebook" ? qsTr("Ebook") : row.kind === "music" ? qsTr("Music") : qsTr("Audiobook")
                            color: Theme.text
                        }
                        Text {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            color: Theme.textMuted
                            text: (row.fileCount === 1 ? qsTr("1 file") : qsTr("%1 files").arg(row.fileCount)) + " · " + sheet.sizeText(row.size)
                        }
                        Icon { visible: row.sendState === "done"; name: "check"; size: 18; color: Theme.accent }
                        IconButton {
                            iconName: "x"
                            tip: row.sendState === "sending" ? qsTr("Stop") : qsTr("Leave out")
                            Accessible.name: tip
                            visible: row.sendState !== "done"
                            onClicked: AddFiles.remove(row.index)
                        }
                    }
                    // Music is filed by its tags, so there is nothing to type.
                    Text {
                        Layout.fillWidth: true
                        visible: row.kind === "music" || row.fixed
                        text: row.title + (row.author.length ? " · " + row.author : "")
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        visible: row.kind !== "music" && !row.fixed
                        columns: sheet.bottom ? 1 : 2
                        TField { Layout.fillWidth: true; text: row.title; placeholderText: qsTr("Title"); Accessible.name: placeholderText; onTextEdited: AddFiles.setTitle(row.index, text); Component.onCompleted: cursorPosition = 0 }
                        TField { Layout.fillWidth: true; text: row.author; placeholderText: qsTr("Author"); Accessible.name: placeholderText; onTextEdited: AddFiles.setAuthor(row.index, text); Component.onCompleted: cursorPosition = 0 }
                    }
                    TProgress { Layout.fillWidth: true; visible: row.sendState === "sending"; value: row.progress }
                    Text {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        wrapMode: Text.Wrap
                        color: row.error.length ? Theme.text : Theme.textMuted
                        text: row.error.length ? row.error : row.sendState === "waiting" ? qsTr("Waiting")
                            : row.sendState === "done" ? qsTr("Added. It shows up in a moment.")
                            : row.kind === "music" && !AddFiles.musicReady ? qsTr("Needs the Get music service: connect it below.")
                            : row.kind !== "music" && !AddFiles.booksReady ? qsTr("Needs Audiobookshelf, see below.")
                            : row.kind === "music" && row.extras > 0 ? qsTr("Pictures and PDFs next to the songs are left out.") : ""
                    }
                }
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton {
                visible: AddFiles.count > 0
                primary: true
                enabled: AddFiles.canStart
                text: AddFiles.sending ? qsTr("Adding…") : qsTr("Add")
                onClicked: AddFiles.start()
            }
            TButton { iconName: "plus"; text: qsTr("Choose files…"); enabled: !AddFiles.reading; onClicked: sheet.chooseRequested() }
        }
    }
}
