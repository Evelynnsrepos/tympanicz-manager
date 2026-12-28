// LibraryPage: what is in this Audiobookshelf library (law S1): one tab per library, a toolbar
// (search, sort & filter, play all, shuffle, find podcasts), browse chips (all, authors, series, narrators,
// genres, playlists & collections) and the cover grid. Group chips show group tiles first, then
// that group's items.
import QtQuick
import QtQuick.Controls
import Tympanicz

PageScaffold {
    id: page
    signal openItem(string itemId)
    property int groupRevision: 0   // bumped to recompute group tiles
    property string search: ""
    property bool lists: false      // the Playlists & collections view instead of the grid
    readonly property bool grouping: Library.groupField.length > 0 && Library.groupValue.length === 0
    readonly property var sortKeys: ["title", "author", "series", "added"]
    readonly property var sortNames: [qsTr("Title"), qsTr("Author"), qsTr("Series"), qsTr("Recently added")]

    readonly property bool podcasts: Abs.libraries.some(l => l.id === Library.libraryId && l.mediaType === "podcast")

    // Where you are in here, for the phone's Back (BackTrail); null until the server's libraries are known.
    readonly property var place: Library.libraryId.length === 0 ? null
        : { library: Library.libraryId, lists: lists, field: Library.groupField, value: Library.groupValue, list: lists ? playlists.openId : "" }
    function show(p) {
        Library.libraryId = p.library
        Library.groupField = p.field   // clears the value, so set it first
        Library.groupValue = p.value
        lists = p.lists
        if (lists) playlists.open(p.list)
    }
    onVisibleChanged: if (visible && Abs.online) Library.reload()   // new books, also from other devices

    title: Library.groupValue.length > 0 ? Library.groupValue : qsTr("Library")
    subtitle: (Abs.online ? "" : qsTr("Offline · downloaded only") + "  ·  ") + qsTr("%n item(s)", "", Library.count)
    tabs: Abs.libraries.map(l => [l.id, l.name])
    currentTab: Library.libraryId
    onTabActivated: (key) => Library.libraryId = key
    flickable: lists ? playlists.view : grouping ? groupGrid : grid

    Connections { target: Library; function onCountChanged() { page.groupRevision++ } }
    onSearchChanged: if (!grouping) Library.filter = search

    function playAll(shuffle) {
        App.playList(Library.entries(), shuffle ? Math.floor(Math.random() * Library.count) : 0, shuffle)
    }

    toolbar: Column {
        spacing: Theme.spacing
        Row {
            width: parent.width
            spacing: Theme.spacing
            TField {
                id: field
                width: parent.width - tools.width - parent.spacing
                placeholderText: page.compact ? qsTr("Search") : qsTr("Search title, author, series, narrator")
                text: page.search
                onTextChanged: page.search = text
            }
            Row {
                id: tools
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.spacing * 0.6
                TComboBox {
                    visible: !page.compact
                    width: 190
                    model: page.sortNames
                    currentIndex: Math.max(0, page.sortKeys.indexOf(Library.sortBy))
                    onActivated: Library.sortBy = page.sortKeys[currentIndex]
                }
                Chip {
                    visible: !page.compact
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Downloaded")
                    iconName: "download"
                    on: Library.downloadedOnly
                    onClicked: Library.downloadedOnly = !Library.downloadedOnly
                }
                IconButton {
                    visible: page.compact
                    iconName: "sliders-horizontal"
                    active: true
                    toggle: Library.downloadedOnly
                    tip: qsTr("Sort & filter")
                    Accessible.name: tip
                    onClicked: sortSheet.open()
                }
                IconButton {
                    visible: page.podcasts && Podcasts.canManage
                    iconName: "podcast"
                    tip: qsTr("Find podcasts")
                    Accessible.name: tip
                    onClicked: findSheet.open()
                }
                IconButton {
                    visible: !Ui.phone
                    iconName: "plus"
                    tip: qsTr("Add files")
                    Accessible.name: tip
                    onClicked: Nav.addFiles()
                }
                IconButton {
                    visible: !page.grouping && !page.podcasts && Library.count > 0
                    iconName: "play"
                    tip: qsTr("Play all")
                    Accessible.name: tip
                    onClicked: page.playAll(false)
                }
                IconButton {
                    visible: !page.grouping && !page.podcasts && Library.count > 1
                    iconName: "shuffle"
                    tip: qsTr("Shuffle")
                    Accessible.name: tip
                    onClicked: page.playAll(true)
                }
            }
        }
        // Browse chips (L1 views). In a group, the first chip leads back to the group list.
        Flickable {
            width: parent.width
            height: chips.implicitHeight
            contentWidth: chips.implicitWidth
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            Row {
                id: chips
                spacing: Theme.spacing * 0.6
                Chip {
                    visible: Library.groupValue.length > 0
                    iconName: "arrow-left"
                    text: qsTr("All %1").arg(chipRep.model.find(m => m[0] === Library.groupField)?.[1] ?? "")
                    onClicked: Library.groupValue = ""
                }
                Repeater {
                    id: chipRep
                    model: [["", qsTr("All")], ["author", qsTr("Authors & artists")], ["album", qsTr("Albums")], ["series", qsTr("Series")],
                            ["narrator", qsTr("Narrators")], ["genre", qsTr("Genres")]]
                    Chip {
                        required property var modelData
                        visible: Library.groupValue.length === 0
                        text: modelData[1]
                        on: !page.lists && Library.groupField === modelData[0]
                        onClicked: { page.lists = false; Library.groupField = modelData[0]; page.groupRevision++ }
                    }
                }
                // ABS playlists and collections live with the library that stores them (law N4).
                Chip {
                    visible: Library.groupValue.length === 0
                    text: qsTr("Playlists & collections")
                    on: page.lists
                    onClicked: page.lists = true
                }
            }
        }
    }

    PlaylistsPage {
        id: playlists
        anchors.fill: parent
        visible: page.lists
        onOpenItem: (id) => page.openItem(id)
    }

    GridView {
        id: groupGrid
        anchors.fill: parent
        visible: page.grouping && !page.lists
        clip: true
        model: visible && page.groupRevision >= 0 ? Library.groups(Library.groupField)
                                                    .filter(g => g.name.toLowerCase().indexOf(page.search.toLowerCase()) >= 0) : []
        cellWidth: Ui.cellWidth(width)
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
            menu: false
            onClicked: Library.groupValue = modelData.name
            onPlayClicked: Library.groupValue = modelData.name
        }
    }

    GridView {
        id: grid
        anchors.fill: parent
        visible: !page.grouping && !page.lists
        clip: true
        model: Library
        cellWidth: Ui.cellWidth(width)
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
            fresh: Podcasts.freshShows.indexOf(itemId) >= 0
            onPlayClicked: Podcasts.shows[itemId] ? page.openItem(itemId) : App.playItem(itemId, "")
        }
    }

    FindPodcastsSheet { id: findSheet }

    // Phones: sort and filter fold into one sheet (P5).
    TaskSheet {
        id: sortSheet
        title: qsTr("Sort & filter")
        Column {
            width: parent.width
            spacing: Theme.spacing
            Heading { level: 3; text: qsTr("Sort by") }
            Flow {
                width: parent.width
                spacing: Theme.spacing * 0.6
                Repeater {
                    model: page.sortKeys.length
                    Chip {
                        required property int index
                        text: page.sortNames[index]
                        on: Library.sortBy === page.sortKeys[index]
                        onClicked: Library.sortBy = page.sortKeys[index]
                    }
                }
            }
            Heading { level: 3; text: qsTr("Show") }
            Chip {
                text: qsTr("Downloaded only")
                iconName: "download"
                on: Library.downloadedOnly
                onClicked: Library.downloadedOnly = !Library.downloadedOnly
            }
        }
    }

    // The five states (law FB1, INPUT.md §6) for the item grid.
    StateView {
        readonly property bool filtered: page.search.length > 0 || Library.downloadedOnly
        anchors { fill: parent; topMargin: page.headerHeight }
        mode: page.grouping || page.lists || Library.count > 0 ? ""
            : Abs.busy && Abs.online ? "loading"
            : filtered ? "empty" : !Abs.online ? "offline" : "empty"
        text: filtered ? qsTr("Nothing matches.") : !Abs.online ? qsTr("Nothing from this library is downloaded yet.")
            : canFind ? qsTr("No podcasts yet.") : qsTr("Nothing in this library yet.")
        readonly property bool canFind: page.podcasts && Podcasts.canManage && Abs.online
        actionText: filtered ? qsTr("Clear filters") : canFind ? qsTr("Find podcasts") : ""
        onActed: if (!filtered) findSheet.open(); else { page.search = ""; Library.downloadedOnly = false }
    }
}
