// LibraryPage: searchable, sortable grid of the selected library, plus browsing by author,
// series, narrator and genre (group tiles -> items in that group).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    signal openItem(string itemId)
    property int groupRevision: 0   // bumped to recompute group tiles
    Connections { target: Library; function onCountChanged() { page.groupRevision++ } }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        // Library switcher: each library is a giant title; the open one carries the accent line.
        LineTabs {
            Layout.fillWidth: true
            visible: Abs.libraries.length > 0
            level: 1
            model: Abs.libraries.map(l => [l.id, l.name])
            current: Library.libraryId
            onActivated: (key) => Library.libraryId = key
        }
        Heading { visible: Abs.libraries.length === 0; level: 1; text: qsTr("Library") }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TField {
                id: search
                Layout.fillWidth: true
                placeholderText: qsTr("Search title, author, series, narrator")
                onTextChanged: if (!groupGrid.visible) Library.filter = text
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
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing / 2
            Repeater {
                model: [["", qsTr("All")], ["author", qsTr("Authors & artists")], ["album", qsTr("Albums")], ["series", qsTr("Series")],
                        ["narrator", qsTr("Narrators")], ["genre", qsTr("Genres")]]
                TButton {
                    required property var modelData
                    text: modelData[1]
                    primary: Library.groupField === modelData[0]
                    onClicked: { Library.groupField = modelData[0]; page.groupRevision++ }
                }
            }
            TButton {
                visible: Library.groupValue.length > 0
                text: "← " + Library.groupValue
                onClicked: Library.groupValue = ""
            }
            TButton {
                visible: !groupGrid.visible && Library.count > 0
                text: Library.groupValue.length > 0 ? qsTr("▶ Play all") : qsTr("▶ Play all")
                onClicked: App.playList(Library.entries(), 0)
            }
            TButton {
                visible: !groupGrid.visible && Library.count > 1
                text: qsTr("⤮ Shuffle")
                onClicked: { Queue.shuffle = false; App.playList(Library.entries(), Math.floor(Math.random() * Library.count)); Queue.shuffle = true }
            }
            Item { Layout.fillWidth: true }
            Text { text: qsTr("%n item(s)", "", Library.count); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85 }
        }

        GridView {
            id: groupGrid
            visible: Library.groupField.length > 0 && Library.groupValue.length === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: visible && page.groupRevision >= 0 ? Library.groups(Library.groupField)
                                                        .filter(g => g.name.toLowerCase().indexOf(search.text.toLowerCase()) >= 0) : []
            cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 180)))
            cellHeight: cellWidth + 60
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemCard {
                required property var modelData
                width: groupGrid.cellWidth
                height: groupGrid.cellHeight
                itemId: modelData.itemId
                title: modelData.name
                author: qsTr("%n item(s)", "", modelData.count)
                cover: Abs.coverUrl(modelData.itemId)
                onClicked: Library.groupValue = modelData.name
                onPlayClicked: Library.groupValue = modelData.name
            }
        }

        GridView {
            id: grid
            visible: !groupGrid.visible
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
