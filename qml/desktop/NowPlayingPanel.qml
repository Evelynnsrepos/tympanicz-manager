// NowPlayingPanel: the lists that belong to what is playing, as LineTabs: chapters, bookmarks,
// up next, trims, lyrics (current line filled as sung, tap to seek) and a made audiobook's text. One component for the
// desktop Now playing station, the Wide docked column and the phone lists sheet (MAP.md rule 5).
import QtQuick
import QtQuick.Controls
import Tympanicz

Item {
    id: panel
    property var player: Player
    // Each channel has its own queue; the panel shows the one of the channel it is showing.
    readonly property string channel: player === Mixer.music ? "music" : "speech"
    readonly property var queue: channel === "music" ? MusicQueue : SpeechQueue
    readonly property bool music: player.itemId.startsWith("nd:") || player.itemId.startsWith("yt:")
    readonly property bool chaptered: player.chapters.length > 1
    property bool withText: true   // the phone shows it in place of the cover instead
    readonly property bool hasText: withText && !music && ReadAlong.available
    readonly property var tabs: (music ? [["lyrics", qsTr("Lyrics")]] : hasText ? [["text", qsTr("Text")]] : [])
        .concat(chaptered ? [["chapters", qsTr("Chapters")]] : [])
        .concat(music ? [] : [["bookmarks", qsTr("Bookmarks")]])
        .concat([["queue", qsTr("Up next")], ["trims", qsTr("Trims")]])
    property string tab: ""
    // The text is on or off for all books (ReadAlong.shown); every other tab is only this panel's.
    readonly property string shown: hasText && ReadAlong.shown ? "text"
                                  : tab !== "text" && tabs.some(t => t[0] === tab) ? tab : tabs[hasText ? 1 : 0][0]
    function show(key) { if (hasText) ReadAlong.shown = key === "text"; tab = key }

    LineTabs {
        id: header
        width: parent.width
        level: 2
        model: panel.tabs
        current: panel.shown
        onActivated: (key) => panel.show(key)
    }

    Item {
        anchors { left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom; topMargin: Theme.spacing }

        ListView {
            id: chapters
            anchors.fill: parent
            visible: panel.shown === "chapters"
            clip: true
            model: visible ? panel.player.chapters : []
            currentIndex: panel.player.chapterIndex
            onVisibleChanged: if (visible) positionViewAtIndex(currentIndex, ListView.Center)
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                required property var modelData
                required property int index
                readonly property bool now: index === panel.player.chapterIndex
                width: ListView.view.width
                onClicked: panel.player.seekChapter(index)
                contentItem: Item {
                    implicitHeight: Ui.touchMin
                    // The current chapter fills from the left as it plays (Signal: a solid flood row).
                    Rectangle {
                        visible: parent.parent.now && Ui.flood
                        anchors.fill: parent
                        color: Theme.accent
                    }
                    Rectangle {
                        visible: parent.parent.now
                        height: parent.height; radius: Theme.radiusSmall
                        width: parent.width * Math.max(0, Math.min(1, (panel.player.position - modelData.start) / Math.max(1, modelData.end - modelData.start)))
                        color: Ui.flood ? Theme.accentText : Theme.accent; opacity: 0.12
                    }
                    Text {
                        anchors { left: parent.left; right: len.left; verticalCenter: parent.verticalCenter; leftMargin: Theme.spacing * 0.6 }
                        text: modelData.title
                        color: parent.parent.now ? (Ui.flood ? Theme.accentText : Theme.accent) : Theme.text
                        font.weight: parent.parent.now && Ui.flood ? Font.Bold : Font.Normal
                        elide: Text.ElideRight
                    }
                    Text {
                        id: len
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: Theme.spacing * 0.6 }
                        text: parent.parent.now ? App.formatTime(panel.player.position - modelData.start) + " / " + App.formatTime(modelData.end - modelData.start)
                                                : App.formatTime(modelData.end - modelData.start)
                        color: parent.parent.now && Ui.flood ? Theme.accentText : Theme.textMuted
                    }
                }
                background: Rectangle { radius: Theme.radiusSmall; color: parent.hovered ? Theme.surfaceAlt : "transparent" }
            }
        }

        ListView {
            id: marks
            anchors.fill: parent
            visible: panel.shown === "bookmarks"
            clip: true
            property int revision: 0
            Connections { target: Abs; function onBookmarksChanged() { marks.revision++ } }
            model: visible && marks.revision >= 0 && panel.player.itemId.length ? Abs.bookmarksFor(panel.player.itemId) : []
            delegate: ItemDelegate {
                required property var modelData
                width: ListView.view.width
                onClicked: panel.player.seek(modelData.time)
                contentItem: Row {
                    spacing: Theme.spacing
                    Text { width: parent.width - markTime.width - markRemove.width - Theme.spacing * 2; anchors.verticalCenter: parent.verticalCenter; text: modelData.title; color: Theme.text; elide: Text.ElideRight }
                    Text { id: markTime; anchors.verticalCenter: parent.verticalCenter; text: App.formatTime(modelData.time); color: Theme.textMuted }
                    IconButton { id: markRemove; iconName: "x"; tip: qsTr("Remove bookmark"); onClicked: Abs.removeBookmark(panel.player.itemId, modelData.time) }
                }
                background: Rectangle { radius: Theme.radiusSmall; color: parent.hovered ? Theme.surfaceAlt : "transparent" }
            }
            Text { anchors.centerIn: parent; visible: marks.count === 0; text: qsTr("No bookmarks yet"); color: Theme.textMuted }
        }

        ListView {
            id: upNext
            anchors.fill: parent
            visible: panel.shown === "queue"
            clip: true
            model: panel.queue.entries
            delegate: ItemDelegate {
                required property var modelData
                required property int index
                width: ListView.view.width
                onClicked: App.playQueuePosition(index, panel.channel)
                contentItem: Row {
                    spacing: Theme.spacing * 0.6
                    Text { id: num; anchors.verticalCenter: parent.verticalCenter; text: (index + 1) + "."; color: Theme.textMuted }
                    Text {
                        width: parent.width - num.width - up.width - rm.width - Theme.spacing * 1.8
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.title + (modelData.author ? " – " + modelData.author : "") + (modelData.auto ? " · " + qsTr("similar song") : "")
                        color: index === panel.queue.index ? Theme.accent : Theme.text
                        elide: Text.ElideRight
                    }
                    IconButton { id: up; iconName: "arrow-up"; opacity: index > 0 ? 1 : 0; enabled: index > 0; tip: qsTr("Move up"); onClicked: panel.queue.move(index, index - 1) }
                    IconButton { id: rm; iconName: "x"; tip: qsTr("Remove from queue"); onClicked: panel.queue.removeAt(index) }
                }
                background: Rectangle { radius: Theme.radiusSmall; color: parent.hovered ? Theme.surfaceAlt : "transparent" }
            }
            Text { anchors.centerIn: parent; visible: upNext.count === 0; text: qsTr("Queue is empty"); color: Theme.textMuted }
        }

        Loader {
            anchors.fill: parent
            active: panel.shown === "trims"   // loads only while shown (law M4)
            sourceComponent: Component { TrimEditor {} }
        }

        LyricsView {
            anchors.fill: parent
            visible: panel.shown === "lyrics"
            player: panel.player
        }

        ReadAlongView {
            anchors.fill: parent
            visible: panel.shown === "text"
        }
    }
}
