// HomePage: what to play next (law S1): on-device suggestions and the server's shelves (continue
// listening, recently added, ...), on PageScaffold with the greeting as its title.
import QtQuick
import QtQuick.Controls
import Tympanicz

PageScaffold {
    id: home
    signal openItem(string itemId)
    property var shelves: []
    property var suggested: []   // on-device suggestions, refreshed when the library or progress changes
    property bool marked: false  // something was marked as played: fetch the shelves once the server knows
    // From every podcast library, whichever library is open.
    readonly property var fresh: Podcasts.recent.length === 0 ? [] : [{ label: qsTr("New episodes"), type: "episode",
        entities: Podcasts.recent.map(e => ({ id: e.itemId, recentEpisode: { id: e.episodeId, title: e.title }, media: { metadata: { title: e.author } } })) }]
    readonly property var served: shelves.filter(s => fresh.length === 0 || s.id !== "newest-episodes")
    readonly property int hour: new Date().getHours()

    title: hour < 5 ? qsTr("Up late") : hour < 12 ? qsTr("Good morning") : hour < 18 ? qsTr("Good afternoon") : qsTr("Good evening")
    subtitle: Abs.username + "  ·  " + Qt.formatDate(new Date(), "dddd d MMMM")
    flickable: list

    toolbar: Handoff.offers.length > 0 || Wrapped.fresh > 0 ? offers : null
    Component {
        id: offers
        Flow {
            spacing: Theme.spacing
            TButton {   // December and January, until it was opened
                visible: Wrapped.fresh > 0
                height: Ui.touchMin + Theme.spacing
                iconName: "audio-lines"
                text: qsTr("Your %1, wrapped").arg(Wrapped.fresh)
                onClicked: Nav.wrapped(Wrapped.fresh)
            }
            Repeater {
                model: Handoff.offers
                ContinuePill { width: Math.min(420, home.width) }
            }
        }
    }

    onVisibleChanged: if (visible) refresh()
    Connections { target: Qt.application; function onStateChanged() { if (Qt.application.state === Qt.ApplicationActive) home.refresh() } }
    function refresh() { if (Library.libraryId.length > 0 && Abs.online) Abs.fetchShelves(Library.libraryId) }
    function refreshSuggestions() { suggested = Library.suggestions(16) }
    Component.onCompleted: refresh()
    Connections { target: Library; function onLibraryIdChanged() { home.refresh() } }
    Connections { target: Library; function onCountChanged() { home.refreshSuggestions() } }
    Connections {
        target: Abs
        function onProgressChanged() {
            home.refreshSuggestions()
            if (home.marked) { home.marked = false; home.refresh() }
        }
    }
    Connections { target: App; function onFinishedSet() { home.marked = true } }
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

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        spacing: Theme.spacing * 2
        // Suggestions are a shelf of their own, first, so the list never has a header that grows.
        model: (home.suggested.length > 0 ? [{ label: qsTr("Suggested for you"), suggested: true, entities: home.suggested }] : [])
               .concat(home.served.slice(0, 1), home.fresh, home.served.slice(1))   // the server's first is "Continue listening"
        delegate: Column {
            id: shelf
            required property var modelData
            width: ListView.view.width
            spacing: Theme.spacing
            Heading { text: shelf.modelData.label }
            ListView {
                id: row
                // Same tile size as the library grid (law S5).
                readonly property real tile: Ui.cellWidth(width)
                width: parent.width
                height: tile + 70
                orientation: ListView.Horizontal
                clip: true
                model: shelf.modelData.entities   // no spacing: ItemCard carries its own gutter, as in the grid
                delegate: ItemCard {
                    required property var modelData
                    readonly property bool sug: shelf.modelData.suggested === true
                    readonly property var ep: sug ? null : modelData.recentEpisode
                    width: row.tile
                    height: row.tile + 70
                    itemId: sug ? modelData.itemId : modelData.id
                    title: sug ? modelData.title : ep ? ep.title : modelData.media.metadata.title
                    author: sug ? modelData.reason : ep ? modelData.media.metadata.title : (modelData.media.metadata.authorName || "")
                    cover: Abs.coverUrl(itemId)
                    progress: !sug && modelData.userMediaProgress ? modelData.userMediaProgress.progress : 0
                    downloaded: Downloads.isDownloaded(itemId, ep ? ep.id : "")
                    episodeId: ep ? ep.id : ""
                    person: sug ? "" : (modelData.media.metadata.authorName || "")
                    onClicked: home.openItem(itemId)
                    onPlayClicked: Podcasts.shows[itemId] && !ep ? home.openItem(itemId) : App.playItem(itemId, ep ? ep.id : "")
                }
            }
        }
        ScrollBar.vertical: ScrollBar {}
    }

    // The five states (law FB1, INPUT.md §6).
    StateView {
        readonly property bool noServer: Abs.serverUrl.length === 0
        anchors { fill: parent; topMargin: home.headerHeight }
        mode: list.count > 0 ? "" : !noServer && !Abs.online ? "offline" : Abs.busy ? "loading" : "empty"
        text: mode === "offline" ? qsTr("Offline. Your downloads are in Downloads.")
            : noServer ? qsTr("Connect a server to see what to play next.")
            : qsTr("Nothing here yet. Pick a library in Library.")
        actionText: mode === "offline" ? qsTr("Open Downloads") : noServer ? qsTr("Connect a server") : qsTr("Open Library")
        onActed: Nav.go(mode === "offline" ? "downloads" : noServer ? "settings" : "library")
    }
}
