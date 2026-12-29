// SharedChaptersSheet: the chapters of an audiobook that another device makes (SharedBooks), opened from
// SharedBookRow under Create. Once the book is on the server they can be played and downloaded here as well.
import QtQuick
import QtQuick.Layouts
import Tympanicz

TaskSheet {
    id: sheet
    property string bookId               // its id on the device that makes it
    property var item: null
    readonly property var book: SharedBooks.books.length >= 0 && bookId ? SharedBooks.book(bookId) : ({})
    readonly property string serverId: book.serverId || ""
    readonly property int files: book.files || 0
    function load() { if (opened && serverId) Abs.fetchItem(serverId) }
    function show(id) {
        bookId = id
        item = serverId ? Downloads.offlineItem(serverId) : null
        if (item && !item.id) item = null
        open()
    }
    onOpened: load()
    onFilesChanged: load()               // one more chapter
    Connections {
        target: Abs
        function onItemLoaded(data) { if (data.id === sheet.serverId) sheet.item = data }
    }

    title: qsTr("Chapters")
    ColumnLayout {
        width: parent.width
        spacing: Theme.spacing
        Text { Layout.fillWidth: true; text: sheet.book.title || ""; color: Theme.textMuted; elide: Text.ElideRight }
        ChapterList {
            id: chapters
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(240, Ui.windowHeight * 0.85 - y - Theme.spacing * 9 - Theme.fontSize * 3)
            itemId: sheet.serverId
            title: sheet.book.title || ""
            item: sheet.item
            book: sheet.book
            onPlayed: sheet.close()
        }
    }
}
