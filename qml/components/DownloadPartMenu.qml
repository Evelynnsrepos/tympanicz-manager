// DownloadPartMenu: which part of a book to download, counted from where you are: the next hours, this
// chapter, the next chapters, or the rest.
import QtQuick
import QtQuick.Controls
import Tympanicz

Menu {
    id: menu
    property string itemId
    property string bookTitle
    property real length: 0
    property var chapters: []
    property real place: 0
    readonly property int chapter: chapters.findIndex(c => place >= c.start && place < c.end)
    readonly property var choices: {
        const out = [1, 3, 5].filter(h => place + h * 3600 < length)
            .map(h => [h === 1 ? qsTr("Next hour") : qsTr("Next %1 hours").arg(h), place, place + h * 3600])
        if (chapter >= 0 && chapters.length > 1) {
            out.push([qsTr("This chapter"), chapters[chapter].start, chapters[chapter].end])
            if (chapter + 5 < chapters.length) out.push([qsTr("Next 5 chapters"), place, chapters[chapter + 5].end])
        }
        out.push([place > 1 ? qsTr("The rest of the book") : qsTr("The whole book"), place > 1 ? place : 0, length])
        return out
    }
    function show() {
        place = Sync.resumeTime(itemId, "")
        if (place > length - 60) place = 0   // finished: from the start again
        popup()
    }
    topPadding: Theme.spacing * 0.6
    bottomPadding: Theme.spacing * 0.6
    background: Rectangle {
        implicitWidth: 240
        radius: Theme.radius
        color: Theme.background   // opaque base under the translucent surface
        border.color: Theme.border
        Rectangle { anchors.fill: parent; radius: parent.radius; color: Theme.surface }
    }
    Instantiator {
        model: menu.choices
        delegate: ThemedMenuItem {
            required property var modelData
            text: modelData[0]
            iconName: "download"
            onTriggered: { Downloads.downloadPart(menu.itemId, "", modelData[1], modelData[2], menu.bookTitle); Nav.toast(qsTr("Downloading %1").arg(menu.bookTitle)) }
        }
        onObjectAdded: (index, object) => menu.insertItem(index, object)
        onObjectRemoved: (index, object) => menu.removeItem(object)
    }
}
