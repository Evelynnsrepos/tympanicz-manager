// ReaderView: the reader on phones and tablets: ReaderContent as a full-screen sheet that shows
// while a book is open. Back or the close button stops read-aloud and closes the book.
import QtQuick
import QtQuick.Controls
import Tympanicz

Popup {
    id: view
    parent: Overlay.overlay
    x: 0; y: 0
    width: parent.width
    height: parent.height
    modal: true
    visible: Reader.open || Reader.busy
    closePolicy: Popup.CloseOnEscape
    onClosed: if (Reader.open || Reader.busy) { ReadAloud.stop(); Reader.close() }   // else it closed by itself
    leftPadding: Ui.safe.left
    rightPadding: Ui.safe.right
    topPadding: Ui.safe.top
    bottomPadding: Ui.safe.bottom
    background: Rectangle { color: Theme.background }
    contentItem: ReaderContent { onCloseRequested: view.close() }
}
