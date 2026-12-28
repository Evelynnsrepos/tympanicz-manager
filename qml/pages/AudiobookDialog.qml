// AudiobookDialog: turn the open ebook, or the server ebook or local file given as `book` (PDF, EPUB and Word files via
// Read4U, text files with any voice), into an offline audiobook: pick the voice engine (system, a local
// Piper model or Read4U with its settings), start (or first choose the chapters)/cancel, and follow progress. Or have another device make it
// (MakeTarget). The result appears under Create and Downloads.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent.width - 32, 560)
    height: Math.min(implicitHeight, parent.height - 32)
    modal: true
    padding: Theme.spacing * 2
    background: Rectangle { radius: Theme.radius; color: Theme.surface; border.color: Theme.border }
    // { itemId, title, format } of a server book that is not open in the reader, or { file, title } on
    // this device; null = the open EPUB.
    property var book: null
    readonly property bool needsRead4U: book !== null && (book.format === "pdf" || /\.(pdf|epub|docx)$/i.test(book.file || ""))
    function startElsewhere() {
        if (!book) MakeElsewhere.request(Reader.itemId, Reader.title, "epub")
        else if (book.file) MakeElsewhere.requestFile(book.file, book.title)
        else MakeElsewhere.request(book.itemId, book.title, book.format || "epub")
        close()
        Nav.toast(qsTr("You can follow the audiobook under Create."))
    }
    function start(choose) {
        if (!book) AudiobookMaker.make(choose)
        else if (book.file) AudiobookMaker.makeFromFile(book.file, choose)
        else AudiobookMaker.makeFromItem(book.itemId, book.title, book.format, choose)
    }
    Connections { target: AudiobookMaker; function onChaptersReady() { dlg.close() } }   // Main shows them
    onOpened: if (needsRead4U) AudiobookMaker.engine = "read4u"

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        // The choices scroll when the window is too low for them; progress and the buttons stay.
        Flickable {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: choices.implicitHeight
            contentHeight: choices.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ColumnLayout {
                id: choices
                width: parent.width
                spacing: Theme.spacing

                Text { text: qsTr("Make an audiobook"); color: Theme.text; font.bold: true; font.pixelSize: Theme.fontSize * 1.3 }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    color: Theme.textMuted
                    text: qsTr("The introduction and the first chapter of \"%1\" are made now. Each later chapter is made when you get close to it, or ahead of time from Create. With Choose chapters, only what you pick is made.").arg(dlg.book ? dlg.book.title : Reader.title)
                }
                MakeTarget { id: target; Layout.fillWidth: true }
                RowLayout {
                    visible: !target.elsewhere
                    TCheckBox {
                        autoExclusive: true
                        text: qsTr("System voice")
                        enabled: AudiobookMaker.systemVoiceCanSave && !dlg.needsRead4U
                        checked: AudiobookMaker.engine === "system"
                        onClicked: AudiobookMaker.engine = "system"
                    }
                    TCheckBox {
                        autoExclusive: true
                        text: qsTr("Piper")
                        enabled: !dlg.needsRead4U
                        checked: AudiobookMaker.engine === "piper"
                        onClicked: AudiobookMaker.engine = "piper"
                    }
                    TCheckBox {
                        autoExclusive: true
                        text: qsTr("Read4U")
                        checked: AudiobookMaker.engine === "read4u"
                        onClicked: AudiobookMaker.engine = "read4u"
                    }
                }
                // How to let the Flatpak start the voice: long, so it scrolls with the choices, and is in sight when it comes.
                VoiceStatus {
                    id: blocked
                    Layout.fillWidth: true
                    visible: help && !target.elsewhere
                    text: AudiobookMaker.status
                    color: Theme.text
                    onHelpChanged: if (help) scroll.contentY = 0
                }
                VoicePicker {
                    visible: AudiobookMaker.engine === "read4u" && !target.elsewhere && voices.length > 0
                    label: qsTr("Voice for this book")
                    voices: Read4U.choices
                    voice: AudiobookMaker.bookVoice
                    onPicked: voice => AudiobookMaker.bookVoice = voice
                }
                Read4USettings { visible: AudiobookMaker.engine === "read4u" && !target.elsewhere; Layout.fillWidth: true }
                GridLayout {
                    visible: AudiobookMaker.engine === "piper" && !target.elsewhere
                    Layout.fillWidth: true
                    columns: 3
                    Text { text: qsTr("Piper program"); color: Theme.text }
                    TField { Layout.fillWidth: true; text: AudiobookMaker.piperPath; onEditingFinished: AudiobookMaker.piperPath = text }
                    TButton { text: qsTr("Browse…"); onClicked: programDialog.open() }
                    Text { text: qsTr("Voice model"); color: Theme.text }
                    TField { Layout.fillWidth: true; text: AudiobookMaker.piperModel; placeholderText: "en_US-amy-medium.onnx"; onEditingFinished: AudiobookMaker.piperModel = text }
                    TButton { text: qsTr("Browse…"); onClicked: modelDialog.open() }
                    Text {
                        Layout.columnSpan: 3
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        color: Theme.textMuted
                        text: qsTr("Get Piper and voices (an .onnx file plus its .onnx.json) from github.com/rhasspy/piper. Everything runs on your computer.")
                    }
                }
            }
        }
        TProgress { Layout.fillWidth: true; visible: AudiobookMaker.busy && !target.elsewhere; value: AudiobookMaker.progress }
        Text { Layout.fillWidth: true; wrapMode: Text.Wrap; visible: AudiobookMaker.status.length > 0 && !blocked.help && !target.elsewhere; text: AudiobookMaker.status; color: Theme.textMuted }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            TButton {
                readonly property bool cancels: AudiobookMaker.busy && !target.elsewhere
                text: cancels ? AudiobookMaker.keeps ? qsTr("Stop for now") : qsTr("Cancel") : qsTr("Close")
                onClicked: cancels ? AudiobookMaker.cancel() : dlg.close()
            }
            TButton { visible: !target.elsewhere; text: qsTr("Choose chapters…"); enabled: !AudiobookMaker.busy; onClicked: dlg.start(true) }
            TButton { text: qsTr("Start"); primary: true; enabled: !AudiobookMaker.busy || target.elsewhere; onClicked: target.elsewhere ? dlg.startElsewhere() : dlg.start(false) }
        }
    }

    FileDialog { id: programDialog; title: qsTr("Piper program"); onAccepted: AudiobookMaker.piperPath = selectedFile.toString() }
    FileDialog { id: modelDialog; title: qsTr("Piper voice model"); nameFilters: [qsTr("Piper voices (*.onnx)")]; onAccepted: AudiobookMaker.piperModel = selectedFile.toString() }
}
