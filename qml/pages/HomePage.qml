// HomePage: personalized shelves from the server (continue listening, recently added, ...).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: home
    signal openItem(string itemId)
    property var shelves: []

    function refresh() { if (Library.libraryId.length > 0 && Abs.online) Abs.fetchShelves(Library.libraryId) }
    Component.onCompleted: refresh()
    Connections {
        target: Library
        function onLibraryIdChanged() { home.refresh() }
    }
    Connections {
        target: Abs
        function onShelvesLoaded(libraryId, list) {
            // Only shelves of items/episodes are playable; author and series shelves come later.
            home.shelves = list.filter(s => ["book", "podcast", "episode"].indexOf(s.type) >= 0)
        }
    }
    Connections {
        target: Player
        function onPlayingChanged() { if (!Player.playing) home.refresh() }
    }

    Text {
        anchors.centerIn: parent
        visible: home.shelves.length === 0 && home.suggested.length === 0
        text: Abs.online ? qsTr("Nothing here yet – pick a library in Library.") : qsTr("Offline. Your downloads are in Downloads.")
        color: Theme.textMuted
    }

    // On-device suggestions, refreshed when the library or progress changes.
    property var suggested: []
    function refreshSuggestions() { suggested = Library.suggestions(16) }
    Connections { target: Library; function onCountChanged() { home.refreshSuggestions() } }
    Connections { target: Abs; function onProgressChanged() { home.refreshSuggestions() } }

    // Greeting stays put above the shelves (a ListView header that changes height scrolls the view).
    Column {
        id: greeting
        anchors { left: parent.left; right: parent.right; top: parent.top }
        Heading {
            level: 1
            readonly property int hour: new Date().getHours()
            text: hour < 5 ? qsTr("Up late") : hour < 12 ? qsTr("Good morning") : hour < 18 ? qsTr("Good afternoon") : qsTr("Good evening")
        }
        Heading {
            level: 3
            bottomPadding: Theme.spacing * 1.5
            text: Abs.username + "  ·  " + Qt.formatDate(new Date(), "dddd d MMMM")
        }
    }

    ListView {
        anchors { left: parent.left; right: parent.right; top: greeting.bottom; bottom: parent.bottom }
        clip: true
        spacing: Theme.spacing * 2
        property bool scrolled: false
        onMovementStarted: scrolled = true
        header: Column {
            width: ListView.view.width
            visible: home.suggested.length > 0
            height: visible ? implicitHeight + Theme.spacing * 2 : 0
            // A header that grows after load would otherwise push it above the top of the view.
            onHeightChanged: if (!ListView.view.scrolled) ListView.view.positionViewAtBeginning()
            spacing: Theme.spacing
            Heading { text: qsTr("Suggested for you") }
            ListView {
                width: parent.width
                height: 250
                orientation: ListView.Horizontal
                clip: true
                spacing: Theme.spacing
                model: home.suggested
                delegate: ItemCard {
                    required property var modelData
                    itemId: modelData.itemId
                    title: modelData.title
                    author: modelData.reason
                    cover: Abs.coverUrl(modelData.itemId)
                    onClicked: home.openItem(modelData.itemId)
                    onPlayClicked: App.playItem(modelData.itemId, "")
                }
            }
        }
        model: home.shelves
        delegate: Column {
            id: shelf
            required property var modelData
            width: ListView.view.width
            spacing: Theme.spacing
            Heading { text: shelf.modelData.label }
            ListView {
                width: parent.width
                height: 250
                orientation: ListView.Horizontal
                clip: true
                spacing: Theme.spacing
                model: shelf.modelData.entities
                delegate: ItemCard {
                    required property var modelData
                    readonly property var ep: modelData.recentEpisode
                    itemId: modelData.id
                    title: ep ? ep.title : modelData.media.metadata.title
                    author: ep ? modelData.media.metadata.title : (modelData.media.metadata.authorName || "")
                    cover: Abs.coverUrl(modelData.id)
                    progress: modelData.userMediaProgress ? modelData.userMediaProgress.progress : 0
                    downloaded: Downloads.isDownloaded(modelData.id, ep ? ep.id : "")
                    onClicked: home.openItem(modelData.id)
                    onPlayClicked: App.playItem(modelData.id, ep ? ep.id : "")
                }
            }
        }
    }
}
