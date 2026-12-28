// EpisodeList: the episodes of one podcast for ItemDialog: filter chips (all, unplayed, downloaded, and what
// is only in the podcast's feed) and the rows, newest first. Phones show all rows and scroll the sheet around it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: list
    property var item: null           // as Abs.itemLoaded gives it
    property bool scrolls: true
    property string filter: ""        // "", unplayed, downloaded, feed
    property var rows: []             // kept while places change, so nothing jumps under the finger
    property bool loading: false
    property string error: ""
    readonly property int step: 100   // long podcasts: this many rows at a time
    property int limit: step
    signal played()

    function fill() {
        if (!item) { rows = []; return }
        if (filter !== "feed") { rows = Podcasts.episodes(item, filter); return }
        const have = (item.media.episodes || []).map(e => e.enclosure ? e.enclosure.url : "")
        rows = rows.filter(r => r.url && have.indexOf(r.url) < 0)   // what the server has fetched by now
    }
    function pick(f) {
        filter = f
        limit = step
        error = ""
        rows = []
        loading = f === "feed"
        if (loading) Podcasts.loadFeed(item)
        else fill()
    }
    onItemChanged: fill()
    Connections {
        target: Podcasts
        function onEpisodesChanged(itemId) { if (list.item && list.item.id === itemId) Abs.fetchItem(itemId) }
        function onFeedLoaded(itemId, episodes, error) {
            if (list.filter !== "feed" || !list.item || list.item.id !== itemId) return
            list.loading = false
            list.error = error
            list.rows = episodes
        }
    }
    spacing: Theme.spacing

    Flow {
        Layout.fillWidth: true
        spacing: Theme.spacing * 0.6
        Repeater {
            model: [["", qsTr("All")], ["unplayed", qsTr("Unplayed")], ["downloaded", qsTr("Downloaded")]]
                   .concat(Podcasts.canManage && list.item && list.item.media.metadata.feedUrl ? [["feed", qsTr("Not on your server")]] : [])
            Chip { required property var modelData; text: modelData[1]; on: list.filter === modelData[0]; onClicked: list.pick(modelData[0]) }
        }
    }
    Text {
        Layout.fillWidth: true
        visible: list.rows.length === 0
        text: list.loading ? qsTr("Loading…") : list.error ? list.error
            : list.filter === "feed" ? qsTr("Your server has every episode in the feed.")
            : list.filter ? qsTr("No episodes here.") : qsTr("No episodes yet. The newest ones show up here once your server has fetched them.")
        color: Theme.textMuted
        wrapMode: Text.Wrap
    }
    ListView {
        id: view
        Layout.fillWidth: true
        Layout.fillHeight: list.scrolls
        Layout.preferredHeight: list.scrolls ? -1 : contentHeight
        interactive: list.scrolls
        clip: true
        spacing: 2
        model: list.rows.slice(0, list.limit)
        ScrollBar.vertical: ScrollBar { visible: list.scrolls }
        delegate: EpisodeRow {
            width: ListView.view.width
            itemId: list.item ? list.item.id : ""
            inFeed: modelData.url !== undefined
            downloaded: !inFeed && Downloads.count >= 0 && Downloads.isDownloaded(itemId, modelData.id)
            queued: !inFeed && Downloads.queue.length >= 0 && Downloads.isQueued(itemId, modelData.id)
            entry: ({ itemId: itemId, episodeId: modelData.id || "", title: modelData.title, duration: modelData.duration || 0,
                      author: list.item ? list.item.media.metadata.title || "" : "", libraryId: list.item ? list.item.libraryId || "" : "" })
            onPlayed: list.played()
        }
        footer: Item {
            width: ListView.view.width
            height: more.visible ? more.height + Theme.spacing : 0
            TButton { id: more; anchors.bottom: parent.bottom; visible: list.rows.length > list.limit; text: qsTr("Show more"); onClicked: list.limit += list.step }
        }
    }
}
