// SearchStation: one search over every source (docs/ui/FLOWS.md F14, MAP.md "SEARCH"). The field
// opens focused with recent searches (kept on this device only) below. Library and On this device
// answer as you type; Music and YouTube ask their servers when you press Enter. Results come in
// groups of five with "Show all", which opens that source's own view. Scope chips narrow it to
// one source. The desktop shows it as the Stage's north station, the phone as a full-screen sheet.
import QtQuick
import QtQuick.Controls
import QtCore
import Tympanicz

Item {
    id: station
    signal done()                          // something was played or opened: the host closes
    property string query: ""
    property string scope: "all"           // all | library | music | youtube | device
    property bool asked: false             // Enter was pressed for this query (server sources)
    function focusField() { field.forceActiveFocus(); field.selectAll() }

    Settings { id: recent; category: "search"; property var items: [] }
    function remember(q) {
        q = q.trim()
        if (q.length < 2) return
        recent.items = [q].concat(recent.items.filter(x => x !== q)).slice(0, 8)
    }
    function ask() {
        asked = true
        remember(query)
        if ((scope === "all" || scope === "music") && Navidrome.signedIn) Navidrome.search(query)
        if (scope === "all" || scope === "youtube") YouTube.search(query)
    }
    onQueryChanged: asked = false

    readonly property string needle: query.trim().toLowerCase()
    readonly property var libraryHits: needle.length ? Library.search(query, 50) : []
    readonly property var deviceHits: needle.length ? Downloads.downloads.filter(d => (d.title + " " + d.author).toLowerCase().indexOf(needle) >= 0) : []
    readonly property var groups: [
        { key: "library", title: qsTr("Library"), items: libraryHits, waiting: false, place: "library" },
        { key: "music", title: qsTr("Music"), items: asked ? Navidrome.songs : [], waiting: !asked || Navidrome.busy, place: "music",
          hidden: !Navidrome.signedIn },
        { key: "youtube", title: qsTr("YouTube"), items: asked ? YouTube.results : [], waiting: !asked || YouTube.busy, place: "youtube" },
        { key: "device", title: qsTr("On this device"), items: deviceHits, waiting: false, place: "downloads" }
    ].filter(g => !g.hidden && (station.scope === "all" || station.scope === g.key))

    function play(group, index) {
        const it = group.items[index]
        if (group.key === "music" || group.key === "youtube") App.playList(group.items, index)
        else if (!it.episodeId && (group.key === "library" || it.mediaType === "book" || Podcasts.shows[it.itemId])) {   // a book's chapters, a show's episodes
            Nav.openItem(it.itemId)
            if (Ui.mobileShell) return   // the details open over the search, and Back returns to it
        }
        else App.playItem(it.itemId, it.episodeId || "")
        remember(query)
        done()
    }
    function showAll(group) {
        if (group.key === "library") Library.filter = query
        remember(query)
        Nav.go(group.place)
        if (group.key === "music") Nav.songsRequested()
        done()
    }

    StationTitle { text: qsTr("Search"); sizeFactor: Ui.mobileShell ? 0.6 : 1 }
    TapHandler {}   // nothing under the station takes clicks

    Column {
        id: head
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Ui.margin }
        spacing: Theme.spacing
        TField {
            id: field
            width: parent.width
            placeholderText: qsTr("Search books, podcasts, music and downloads")
            text: station.query
            onTextChanged: station.query = text
            onAccepted: station.ask()
            Accessible.name: qsTr("Search")
        }
        Flow {
            width: parent.width
            spacing: Theme.spacing * 0.6
            Repeater {
                model: [["all", qsTr("All")], ["library", qsTr("Library")], ["music", qsTr("Music")],
                        ["youtube", qsTr("YouTube")], ["device", qsTr("On this device")]]
                Chip {
                    required property var modelData
                    text: modelData[1]
                    on: station.scope === modelData[0]
                    onClicked: { station.scope = modelData[0]; if (station.asked) station.ask() }
                }
            }
        }
    }

    Flickable {
        anchors { left: parent.left; right: parent.right; top: head.bottom; bottom: parent.bottom; margins: Ui.margin }
        contentHeight: body.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body
            width: parent.width
            spacing: Theme.spacing * 1.5

            // Recent searches while the field is empty.
            Column {
                visible: station.needle.length === 0 && recent.items.length > 0
                width: parent.width
                spacing: Theme.spacing * 0.4
                Item {
                    width: parent.width
                    height: Ui.touchMin
                    Heading { anchors.verticalCenter: parent.verticalCenter; level: 3; text: qsTr("Recent") }
                    Chip { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: qsTr("Clear"); onClicked: recent.items = [] }
                }
                Repeater {
                    model: recent.items
                    ItemDelegate {
                        required property string modelData
                        width: body.width
                        onClicked: { station.query = modelData; station.ask() }
                        contentItem: Row {
                            spacing: Theme.spacing
                            Icon { anchors.verticalCenter: parent.verticalCenter; name: "search"; size: 16; color: Theme.textMuted }
                            Text { anchors.verticalCenter: parent.verticalCenter; text: modelData; color: Theme.text }
                        }
                        background: Rectangle { radius: Theme.radiusSmall; color: parent.hovered ? Theme.surfaceAlt : "transparent" }
                    }
                }
            }

            Repeater {
                model: station.needle.length ? station.groups : []
                Column {
                    id: group
                    required property var modelData
                    readonly property int shown: station.scope === "all" ? Math.min(5, modelData.items.length) : modelData.items.length
                    width: body.width
                    spacing: Theme.spacing * 0.2
                    Item {
                        width: parent.width
                        height: Ui.touchMin
                        Heading { anchors.verticalCenter: parent.verticalCenter; level: 2; text: group.modelData.title }
                        Chip {
                            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                            visible: group.modelData.items.length > 0
                            text: qsTr("Show all")
                            onClicked: station.showAll(group.modelData)
                        }
                    }
                    Text {
                        visible: group.modelData.items.length === 0
                        text: group.modelData.waiting && !station.asked ? qsTr("Press Enter to search here")
                            : group.modelData.waiting ? qsTr("Searching…") : qsTr("No matches")
                        color: Theme.textMuted
                    }
                    Repeater {
                        model: group.shown
                        ItemDelegate {
                            id: row
                            required property int index
                            readonly property var it: group.modelData.items[index]
                            width: group.width
                            height: Ui.touchMin + 8
                            onClicked: station.play(group.modelData, index)
                            contentItem: Row {
                                spacing: Theme.spacing
                                Cover {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 40; height: 40
                                    source: row.it.cover || (group.modelData.key === "library" || group.modelData.key === "device" ? Abs.coverUrl(row.it.itemId) : "")
                                    fallbackText: row.it.title
                                }
                                Column {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - 40 - parent.spacing
                                    Text { width: parent.width; text: row.it.title; color: Theme.text; elide: Text.ElideRight }
                                    Text { width: parent.width; text: row.it.author || ""; color: Theme.textMuted; elide: Text.ElideRight; font.pixelSize: Theme.fontSize * 0.85 }
                                }
                            }
                            background: Rectangle { radius: Theme.radiusSmall; color: parent.hovered ? Theme.surfaceAlt : "transparent" }
                        }
                    }
                }
            }
        }
    }
}
