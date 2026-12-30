// MadeChaptersSheet: the chapters of an audiobook made on this device (AudiobookMaker): which are made (press one to play it), make one, or
// everything from one on, take waiting ones off again, pause, resume later, and the Read4U voice for the rest. Opened from MadeBookRow, and by
// "Choose chapters" in AudiobookDialog.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

TaskSheet {
    id: sheet
    property string itemId
    // downloads and queue are read so this follows what is made and asked for.
    readonly property var book: Downloads.downloads.find(d => d.itemId === itemId) || null
    readonly property var chapters: opened && book && AudiobookMaker.queue && AudiobookMaker.making > -2 ? AudiobookMaker.chapters(itemId) : []
    readonly property int left: chapters.filter(c => c.state !== "made").length
    readonly property bool active: (AudiobookMaker.queue[itemId] || []).length > 0
    readonly property bool remaking: AudiobookMaker.busy && AudiobookMaker.current === itemId && AudiobookMaker.making < 0
    readonly property bool remake: !remaking && !!book && (book.remake || 0) > 0   // its new version waits
    readonly property int stopped: active || !book ? 0 : (book.wanted || []).length
    readonly property string problem: AudiobookMaker.problems[itemId] || ""
    readonly property bool read4u: opened && AudiobookMaker.usesRead4U(itemId)
    readonly property string serverId: Downloads.serverId(itemId) || itemId
    // The chapter you were in goes on where you left off; any other one starts at its beginning.
    function play(index) {
        const c = book.chapters[chapters.slice(0, index).filter(c => c.state === "made").length]
        const at = Sync.resumeTime(serverId, "")
        if (!c || (at > c.start && at < c.end)) App.playItem(itemId, "")
        else App.playFrom(itemId, c.start)
        close()
    }
    function show(id) { itemId = id; open() }
    onOpened: if (read4u && !Read4U.ready) Read4U.refresh()

    title: qsTr("Chapters")
    onBookChanged: if (opened && !book) close()   // removed

    ColumnLayout {
        width: parent.width
        spacing: Theme.spacing
        Text { Layout.fillWidth: true; text: sheet.book ? sheet.book.title : ""; color: Theme.textMuted; elide: Text.ElideRight }
        VoiceStatus {
            Layout.fillWidth: true
            color: Theme.text
            text: sheet.active || sheet.remaking ? AudiobookMaker.current === sheet.itemId ? AudiobookMaker.status : qsTr("Waiting for another audiobook to be made.")
                : sheet.problem ? qsTr("A chapter could not be made: %1").arg(sheet.problem)
                : sheet.remake ? qsTr("Paused. Its new version is not finished yet; until then this one stays.")
                : sheet.stopped > 0 ? qsTr("Paused. Chapters still to come: %1. Finished chapters stay.").arg(sheet.stopped)
                : sheet.left > 0 ? qsTr("Make the chapters you want, in any order.") : qsTr("All chapters are made.")
        }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton { visible: sheet.left < sheet.chapters.length; primary: true; iconName: "play"; text: qsTr("Play"); onClicked: { App.playItem(sheet.itemId, ""); sheet.close() } }
            TButton { visible: AudiobookMaker.waits && (sheet.active || sheet.remaking); primary: true; iconName: "play"; text: qsTr("Resume books in Read4U"); onClicked: Read4U.resumeBooks() }
            TButton { visible: sheet.active || sheet.remaking; primary: true; iconName: "pause"; text: qsTr("Pause"); onClicked: AudiobookMaker.pause(sheet.itemId) }
            TButton { visible: sheet.stopped > 0 || sheet.remake; enabled: !sheet.remake || !AudiobookMaker.busy; primary: true; iconName: "play"; text: qsTr("Resume"); onClicked: AudiobookMaker.goOn(sheet.itemId) }
            TButton { visible: sheet.remake; text: qsTr("Discard the new version"); onClicked: AudiobookMaker.dropRemake(sheet.itemId) }
            TButton { visible: sheet.left > 0; text: qsTr("Next chapter"); onClicked: AudiobookMaker.makeMore(sheet.itemId, 1) }
            TButton { visible: sheet.left > 0; text: qsTr("Make all chapters"); onClicked: AudiobookMaker.makeMore(sheet.itemId, 0) }
        }
        VoicePicker {
            visible: sheet.read4u && sheet.left > 0 && voices.length > 0
            voices: Read4U.choices
            voice: sheet.book && sheet.book.voice || ""
            onPicked: voice => AudiobookMaker.setVoice(sheet.itemId, voice)
        }
        RowLayout {   // phones show no tooltip
            Layout.fillWidth: true
            visible: sheet.left > 1
            spacing: Theme.spacing
            Icon { name: "list-plus"; color: Theme.textMuted; size: 16 }
            Text { Layout.fillWidth: true; text: qsTr("makes it and all after it"); color: Theme.textMuted; wrapMode: Text.Wrap }
        }
        ListView {
            id: list
            Layout.fillWidth: true
            // What the sheet (0.85 of the window at most) has left below its title and the rows above.
            Layout.preferredHeight: Math.min(contentHeight, Math.max(120, Ui.windowHeight * 0.85 - y - Theme.spacing * 9 - Theme.fontSize * 3))
            clip: true
            model: sheet.chapters.length   // a number, so the list keeps its place when a chapter changes
            ScrollBar.vertical: ScrollBar {}
            delegate: RowLayout {
                id: row
                required property int index
                readonly property var chapter: sheet.chapters[index] || ({ title: "", state: "", seconds: 0 })
                readonly property string name: chapter.title || qsTr("Chapter %1").arg(index + 1)
                width: ListView.view.width
                height: Ui.touchMin + Theme.spacing * 2
                spacing: Theme.spacing
                Text { Layout.preferredWidth: Theme.fontSize * 2; text: row.index + 1; color: Theme.textMuted; horizontalAlignment: Text.AlignRight }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    readonly property bool plays: row.chapter.state === "made"
                    Accessible.role: plays ? Accessible.Button : Accessible.StaticText
                    Accessible.name: plays ? qsTr("Play %1").arg(row.name) : row.name
                    Accessible.onPressAction: if (plays) sheet.play(row.index)
                    TapHandler { enabled: parent.plays; onTapped: sheet.play(row.index) }
                    HoverHandler { enabled: parent.plays; cursorShape: Qt.PointingHandCursor }
                    Text { Layout.fillWidth: true; text: row.name; color: Theme.text; elide: Text.ElideRight }
                    Text {
                        Layout.fillWidth: true
                        color: row.chapter.state === "making" ? Theme.accent : Theme.textMuted
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontSize * 0.85
                        text: row.chapter.state === "made" ? App.formatTime(row.chapter.seconds)
                            : [row.chapter.state === "making" ? qsTr("Making, %1%").arg(Math.floor(AudiobookMaker.chapterProgress * 100)) : row.chapter.state === "waiting" ? qsTr("Waiting") : "",
                               qsTr("about %1").arg(App.formatTime(row.chapter.seconds))].filter(t => t).join(" · ")
                    }
                    TProgress { Layout.fillWidth: true; Layout.topMargin: 2; visible: row.chapter.state === "making"; value: AudiobookMaker.chapterProgress }
                }
                Icon { visible: row.chapter.state === "made"; Layout.rightMargin: Theme.spacing; name: "check"; color: Theme.accent }
                IconButton {
                    visible: row.chapter.state === "making" || row.chapter.state === "waiting"
                    iconName: "x"
                    tip: qsTr("Don't make this chapter")
                    Accessible.name: tip + ": " + row.name
                    onClicked: AudiobookMaker.dontMake(sheet.itemId, row.index)
                }
                IconButton {
                    visible: row.chapter.state === ""
                    iconName: "list-plus"
                    tip: qsTr("Make everything from here on")
                    Accessible.name: tip + ": " + row.name
                    onClicked: AudiobookMaker.makeFrom(sheet.itemId, row.index)
                }
                TButton {
                    visible: row.chapter.state === ""
                    text: qsTr("Make")
                    Accessible.name: text + ": " + row.name
                    onClicked: AudiobookMaker.makeChapter(sheet.itemId, row.index)
                }
            }
        }
    }
}
