// LibraryPage: searchable, sortable grid of every item in the selected library.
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

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TField {
                id: search
                Layout.fillWidth: true
                placeholderText: qsTr("Search title, author, series, narrator")
                onTextChanged: Library.filter = text
            }
            ComboBox {
                id: sort
                model: [qsTr("Title"), qsTr("Author"), qsTr("Series"), qsTr("Recently added")]
                readonly property var keys: ["title", "author", "series", "added"]
                currentIndex: Math.max(0, keys.indexOf(Library.sortBy))
                onActivated: Library.sortBy = keys[currentIndex]
            }
            CheckBox {
                text: qsTr("Downloaded")
                checked: Library.downloadedOnly
                onToggled: Library.downloadedOnly = checked
                contentItem: Text { leftPadding: parent.indicator.width + 4; text: parent.text; color: Theme.text; verticalAlignment: Text.AlignVCenter }
            }
        }
        Text { text: qsTr("%n item(s)", "", Library.count); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85 }

        GridView {
            id: grid
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: Library
            cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 180)))
            cellHeight: cellWidth + 70
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemCard {
                width: grid.cellWidth
                height: grid.cellHeight
                itemId: model.itemId
                title: model.title
                author: model.author
                cover: model.cover
                progress: model.progress
                downloaded: model.downloaded
                onClicked: page.openItem(itemId)
                onPlayClicked: App.playItem(itemId, "")
            }
        }
    }
}
