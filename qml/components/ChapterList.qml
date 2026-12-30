// ChapterList: the chapters of an audiobook like a playlist, for ItemDialog and SharedChaptersSheet: press one to
// play it, see which are on this device and download the others. For a book that one of the user's devices makes
// (SharedBooks) also the chapters that aren't made yet, and buttons to have them made there.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: list
    property string itemId               // on Audiobookshelf; "" while nothing of it is there
    property string title
    property var item: null              // as Abs.itemLoaded gives it
    property var book: ({})              // as SharedBooks.book gives it
    property bool scrolls: true
    readonly property int step: 100      // long books: this many rows at a time
    property int limit: step
    signal played()

    readonly property var there: !item ? [] : (item.media.chapters || []).length > 0 ? item.media.chapters
        : (item.media.tracks || []).length > 1 ? item.media.tracks.map(t => ({ title: t.title || "", start: t.startOffset, end: t.startOffset + t.duration })) : []
    // [{title, state, seconds, start (-1: it can't be played yet), end, at (its number among those that are there)}]
    readonly property var rows: {
        let next = 0
        const take = c => ({ title: c.title || there[next].title, state: "made", start: there[next].start, end: there[next].end, seconds: there[next].end - there[next].start, at: next++ })
        if (!book.chapters) return there.map(take)
        // The server can know more chapters than the other device has told so far, or fewer: one is still on its way up.
        let more = there.length - book.chapters.filter(c => c.state === "made").length
        return book.chapters.map(c => next < there.length && (c.state === "made" || more-- > 0) ? take(c)
                                    : { title: c.title, state: c.state, start: -1, end: -1, seconds: c.seconds, at: -1 })
    }
    readonly property int missing: rows.filter(r => r.state !== "made").length
    readonly property bool controls: !!book.chapters && book.takes === true
    readonly property bool whole: Downloads.downloads.length >= 0 && itemId.length > 0 && Downloads.isDownloaded(itemId, "")
    readonly property var parts: Downloads.downloads.length >= 0 && itemId.length > 0 && !whole ? Downloads.parts(itemId, "") : []
    // The chapter you were in goes on where you left off; any other one starts at its beginning.
    function play(r) {
        const at = Sync.resumeTime(itemId, "")
        if (at > r.start && at < r.end) App.playItem(itemId, "")
        else App.playFrom(itemId, r.start)
        played()
    }
    function isHere(r) { return r.at >= 0 && (whole || parts.some(p => p.from <= r.start + 1.5 && p.to >= r.end - 1.5)) }
    function isQueued(r) { return r.at >= 0 && Downloads.queue.some(q => q.itemId === itemId && (!q.part || (q.from <= r.start + 1.5 && q.to >= r.end - 1.5))) }
    spacing: Theme.spacing
    visible: rows.length > 0

    Text {
        Layout.fillWidth: true
        visible: !!list.book.chapters
        color: list.book.problem ? Theme.alert : Theme.textMuted
        wrapMode: Text.Wrap
        text: !visible ? "" : list.book.problem ? qsTr("A chapter could not be made: %1").arg(list.book.problem)
            : [qsTr("%1 of %2 chapters are made.").arg(list.rows.length - list.missing).arg(list.rows.length),
               list.missing === 0 ? "" : !list.book.takes ? qsTr("To have more made from here, turn on \"Make audiobooks here for my other devices\" on %1, in Settings > Read4U.").arg(list.book.from)
                               : !list.book.online ? qsTr("%1 is off. What you ask for is made when it is on again.").arg(list.book.from)
                               : list.book.stopped ? qsTr("Paused.") : ""].filter(t => t).join(" ")
    }
    Flow {
        Layout.fillWidth: true
        spacing: Theme.spacing
        visible: list.controls && list.missing > 0
        TButton { visible: list.book.stopped === true; primary: true; iconName: "play"; text: qsTr("Resume"); onClicked: SharedBooks.ask(list.book.key, "resume") }
        TButton { visible: list.book.working === true; iconName: "pause"; text: qsTr("Pause"); onClicked: SharedBooks.ask(list.book.key, "pause") }
        TButton { visible: list.rows.some(r => r.state === ""); iconName: "list-plus"; text: qsTr("Make all chapters"); onClicked: SharedBooks.ask(list.book.key, "all") }
    }
    ListView {
        id: view
        Layout.fillWidth: true
        Layout.fillHeight: list.scrolls
        Layout.preferredHeight: list.scrolls ? -1 : contentHeight
        interactive: list.scrolls
        clip: true
        model: Math.min(list.rows.length, list.limit)   // a number, so the list keeps its place when a chapter changes
        ScrollBar.vertical: ScrollBar { visible: list.scrolls }
        delegate: RowLayout {
            id: row
            required property int index
            readonly property var chapter: list.rows[index] || ({ title: "", state: "", start: -1, end: -1, seconds: 0, at: -1 })
            readonly property string name: chapter.title || qsTr("Chapter %1").arg(index + 1)
            readonly property bool here: list.isHere(chapter)
            readonly property bool queued: !here && list.isQueued(chapter)
            readonly property bool plays: chapter.at >= 0 && (here || Abs.online)
            readonly property bool current: chapter.at >= 0 && Player.loaded && Player.itemId === list.itemId && Player.chapterIndex === chapter.at
            width: ListView.view.width
            height: Math.max(Ui.touchMin, names.implicitHeight + Theme.spacing)
            spacing: Theme.spacing * 0.5
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Text {
                    id: number
                    anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                    width: Theme.fontSize * 2
                    text: row.index + 1
                    color: row.current ? Theme.accent : Theme.textMuted
                    horizontalAlignment: Text.AlignRight
                }
                Column {
                    id: names
                    anchors { left: number.right; leftMargin: Theme.spacing; right: parent.right; verticalCenter: parent.verticalCenter }
                    Text { width: parent.width; text: row.name; color: row.current ? Theme.accent : row.plays ? Theme.text : Theme.textMuted; elide: Text.ElideRight }
                    Text {
                        width: parent.width
                        color: row.chapter.state === "making" ? Theme.accent : Theme.textMuted
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontSize * 0.85
                        text: [row.here ? qsTr("On this device") : row.queued ? qsTr("Downloading") : row.chapter.at >= 0 ? qsTr("On your server")
                               : row.chapter.state === "made" ? qsTr("Made, on its way to your server")
                               : row.chapter.state === "making" ? qsTr("Making, %1%").arg(Math.floor((list.book.progress || 0) * 100))
                               : row.chapter.state === "waiting" ? qsTr("Is made soon")
                               : row.chapter.state === "asked" ? qsTr("Asked for") : qsTr("Not made yet"),
                               App.formatTime(row.chapter.seconds)].join(" · ")
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    enabled: row.plays
                    cursorShape: Qt.PointingHandCursor
                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Play %1").arg(row.name)
                    onClicked: list.play(row.chapter)
                }
            }
            Icon { visible: row.here; Layout.rightMargin: Theme.spacing; name: "check"; color: Theme.accent }
            IconButton {
                visible: row.chapter.at >= 0 && !row.here
                enabled: !row.queued
                active: enabled
                iconName: "download"
                tip: qsTr("Download this chapter")
                Accessible.name: tip + ": " + row.name
                onClicked: Downloads.downloadPart(list.itemId, "", row.chapter.start, row.chapter.end, list.title)
            }
            IconButton {
                visible: list.controls && (row.chapter.state === "waiting" || row.chapter.state === "making")
                iconName: "x"
                tip: qsTr("Don't make this chapter")
                Accessible.name: tip + ": " + row.name
                onClicked: SharedBooks.ask(list.book.key, "drop", row.index)
            }
            TButton {
                visible: list.controls && row.chapter.state === ""
                text: qsTr("Make")
                Accessible.name: text + ": " + row.name
                onClicked: SharedBooks.ask(list.book.key, "make", row.index)
            }
        }
        footer: Item {
            width: ListView.view.width
            height: more.visible ? more.height + Theme.spacing : 0
            TButton { id: more; anchors.bottom: parent.bottom; visible: list.rows.length > list.limit; text: qsTr("Show more"); onClicked: list.limit += list.step }
        }
    }
}
