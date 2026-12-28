// ContextMenu: the one item menu (law A3: right-click, ⋯ and long-press open the same menu), built
// from Actions.forItem (law A1, docs/ui/INPUT.md §7). Actions that need no screen run in C++ and
// say so with a toast; the rest open their place here. One instance lives in Main.qml and answers
// Nav.menu(item).
import QtQuick
import QtQuick.Controls
import Tympanicz

Menu {
    id: menu
    property var item: ({})
    property var entries: []
    readonly property bool song: /^(nd|yt):/.test(item.itemId || "")   // songs go to Mixes, the rest to Audiobookshelf
    function show(it) {
        item = it
        entries = Actions.forItem(it)
        if (!song && entries.some(e => e.key === "addToPlaylist")) Abs.fetchPlaylists()
        popup()
    }

    function act(key) {
        const it = menu.item
        if (Actions.run(key, it)) {
            const said = { playThere: qsTr("Playing on %1").arg(OtherDevices.current.name || ""), playNext: qsTr("Plays next"), addToQueue: qsTr("Added to queue"),
                           download: qsTr("Downloading %1").arg(it.title), removeDownload: qsTr("Download removed"),
                           markPlayed: it.episodeId ? qsTr("Marked as played") : qsTr("Marked as finished"),
                           markUnplayed: it.episodeId ? qsTr("Marked as not played") : qsTr("Marked as not finished") }
            if (said[key]) Nav.toast(said[key])
            return
        }
        if (key === "details" || (key === "goTo" && it.episodeId)) Nav.openItem(it.itemId)
        else if (key === "read") Reader.openItem(it.itemId, it.title || "", it.ebookFormat || "epub")
        else if (key === "goTo" && it.itemId.startsWith("nd:")) { Navidrome.openArtistOf(it.itemId, it.author); Nav.showArtist() }
        else if (key === "goTo") Nav.link(App.link("author", it.author))
        else if (key === "addToPlaylist") menu.playlists.popup()
    }

    topPadding: Theme.spacing * 0.6
    bottomPadding: Theme.spacing * 0.6
    background: Rectangle {
        implicitWidth: 220
        radius: Theme.radius
        color: Theme.background   // opaque base under the translucent surface
        border.color: Theme.border
        Rectangle { anchors.fill: parent; radius: parent.radius; color: Theme.surface }
    }

    Instantiator {
        model: menu.entries
        delegate: ThemedMenuItem {
            required property var modelData
            text: modelData.label
            iconName: modelData.icon
            onTriggered: menu.act(modelData.key)
        }
        onObjectAdded: (index, object) => menu.insertItem(index, object)
        onObjectRemoved: (index, object) => menu.removeItem(object)
    }

    function addedToMix(id, isNew) {
        const m = Mixes.playlists.find(p => p.id === id)
        Nav.toast(isNew ? qsTr("Added to %1").arg(m.name) : qsTr("Already in %1").arg(m.name), qsTr("Open"), () => Nav.openMix(id))
    }

    // Add to playlist…: the playlists this kind of item can go in, then a new one.
    property Menu playlists: Menu {
        background: Rectangle {
            implicitWidth: 220
            radius: Theme.radius
            color: Theme.background
            border.color: Theme.border
            Rectangle { anchors.fill: parent; radius: parent.radius; color: Theme.surface }
        }
        Instantiator {
            model: menu.song ? Mixes.playlists : Abs.playlists
            delegate: ThemedMenuItem {
                required property var modelData
                text: modelData.name
                iconName: "list-music"
                onTriggered: {
                    if (menu.song) { menu.addedToMix(modelData.id, Mixes.add(modelData.id, menu.item)); return }
                    Abs.addToPlaylist(modelData.id, menu.item.itemId, menu.item.episodeId || "")
                    Nav.toast(qsTr("Added to %1").arg(modelData.name))
                }
            }
            onObjectAdded: (index, object) => menu.playlists.insertItem(index, object)
            onObjectRemoved: (index, object) => menu.playlists.removeItem(object)
        }
        ThemedMenuItem {
            text: qsTr("New playlist with this")
            iconName: "plus"
            onTriggered: {
                if (menu.song) menu.addedToMix(Mixes.create(menu.item.title || "", [menu.item]), true)
                else Abs.createPlaylist(menu.item.title || qsTr("New playlist"), menu.item.libraryId || Library.libraryId,
                                        menu.item.itemId, menu.item.episodeId || "")
            }
        }
    }
}
