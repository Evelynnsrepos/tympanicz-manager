// NowPlaying: large player overlay with cover, chapter list, speed, sleep timer and volume.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Popup {
    id: pop
    parent: Overlay.overlay
    anchors.centerIn: parent
    property bool compact: false   // phone: full screen, cover above controls
    property var player: Player    // which engine to show: Player, or Mixer.side for the second channel
    width: compact ? parent.width : Math.min(parent.width - 40, 1000)
    height: compact ? parent.height : Math.min(parent.height - 40, 680)
    modal: true
    padding: Theme.spacing * 3
    // Opaque: with translucent themes the page underneath would show through and clutter the player.
    background: Rectangle { radius: Theme.radius; color: Theme.background; border.color: Theme.border }

    readonly property var speeds: [0.75, 1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0]
    readonly property var sleepMinutes: [5, 10, 15, 30, 45, 60, 90]

    GridLayout {
        anchors.fill: parent
        columns: pop.compact ? 1 : 2
        columnSpacing: Theme.spacing * 3
        rowSpacing: Theme.spacing

        ColumnLayout {
            id: leftColumn
            Layout.preferredWidth: pop.compact ? pop.availableWidth : 360
            Layout.fillHeight: !pop.compact
            spacing: Theme.spacing
            RowLayout {
                visible: pop.compact
                IconButton { iconName: "chevron-down"; onClicked: pop.close() }
            }
            Cover {
                readonly property real side: pop.compact ? Math.min(pop.availableWidth, pop.availableHeight * 0.35) : Math.min(360, pop.availableHeight * 0.55)
                Layout.preferredWidth: side
                Layout.preferredHeight: side
                Layout.alignment: Qt.AlignHCenter
                radius: Theme.radiusLarge
                layer.enabled: Theme.glow > 0
                layer.effect: GlowEffect {}
                source: pop.player.cover
                fallbackText: pop.player.title
            }
            Heading { Layout.fillWidth: true; text: pop.player.title; font.pixelSize: Theme.fontSize * 2.6; wrapMode: Text.Wrap; maximumLineCount: 2 }
            Text { Layout.fillWidth: true; text: pop.player.author; color: Theme.textMuted; elide: Text.ElideRight }
            Text { Layout.fillWidth: true; text: pop.player.chapterTitle; color: Theme.accent; elide: Text.ElideRight }
            Seekbar {
                id: chapterSeek
                Layout.fillWidth: true
                wavy: true
                from: pop.player.chapterStart
                to: Math.max(pop.player.chapterStart + 1, pop.player.chapterEnd)
                value: pressed ? value : pop.player.position
                onMoved: pop.player.seek(value)
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: App.formatTime(chapterSeek.value - pop.player.chapterStart); color: Theme.textMuted }
                Item { Layout.fillWidth: true }
                Text { text: "-" + App.formatTime((pop.player.chapterEnd - chapterSeek.value) / pop.player.rate); color: Theme.textMuted }
            }
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                IconButton { iconName: "skip-back"; onClicked: pop.player.previousChapter() }
                IconButton { iconName: "rotate-ccw"; onClicked: pop.player.skipBack() }
                IconButton { big: true; iconName: pop.player.playing ? "pause" : "play"; onClicked: pop.player.toggle() }
                IconButton { iconName: "rotate-cw"; onClicked: pop.player.skipForward() }
                IconButton { iconName: "skip-forward"; onClicked: pop.player.nextChapter() }
            }
            Item { Layout.fillHeight: true; visible: !pop.compact }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            // On phones the single grid column would otherwise grow to the widest child.
            Layout.maximumWidth: pop.compact ? pop.availableWidth : pop.availableWidth - leftColumn.width - Theme.spacing * 3
            spacing: Theme.spacing

            Text { text: qsTr("Speed: %1×").arg(pop.player.rate.toFixed(2)); color: Theme.text; font.bold: true }
            Seekbar { Layout.fillWidth: true; from: 0.5; to: 3.0; stepSize: 0.05; value: pop.player.rate; onMoved: pop.player.rate = value }
            Flow {
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                Repeater {
                    model: pop.speeds
                    TButton { required property real modelData; text: modelData + "×"; primary: Math.abs(pop.player.rate - modelData) < 0.01; onClicked: pop.player.rate = modelData }
                }
            }

            Text {
                text: !pop.player.sleep.active ? qsTr("Sleep timer: off")
                      : pop.player.sleep.endOfChapter ? qsTr("Sleep timer: end of chapter")
                      : qsTr("Sleep timer: %1 left").arg(App.formatTime(pop.player.sleep.remaining))
                color: Theme.text
                font.bold: true
                Layout.topMargin: Theme.spacing
            }
            Flow {
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                Repeater {
                    model: pop.sleepMinutes
                    TButton { required property int modelData; text: modelData + " min"; onClicked: pop.player.sleep.startMinutes(modelData) }
                }
                TButton { text: qsTr("End of chapter"); primary: pop.player.sleep.endOfChapter; onClicked: pop.player.sleep.startEndOfChapter() }
                TButton { text: qsTr("+5 min"); visible: pop.player.sleep.active; onClicked: pop.player.sleep.extend(5) }
                TButton { text: qsTr("Off"); visible: pop.player.sleep.active; onClicked: pop.player.sleep.cancel() }
            }

            RowLayout {
                Layout.topMargin: Theme.spacing
                Text { text: qsTr("Volume"); color: Theme.text; font.bold: true }
                Seekbar { Layout.fillWidth: true; from: 0; to: 1; value: pop.player.volume; onMoved: pop.player.volume = value }
            }

            Flow {
                Layout.topMargin: Theme.spacing
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                TButton { text: qsTr("Chapters"); primary: lists.currentIndex === 0; onClicked: lists.currentIndex = 0 }
                TButton { text: qsTr("Bookmarks"); primary: lists.currentIndex === 1; onClicked: lists.currentIndex = 1 }
                TButton { text: qsTr("Queue"); primary: lists.currentIndex === 2; onClicked: lists.currentIndex = 2 }
                TButton { text: qsTr("Trims"); primary: lists.currentIndex === 3; onClicked: lists.currentIndex = 3 }
                TButton { text: qsTr("Lyrics"); primary: lists.currentIndex === 4; onClicked: lists.currentIndex = 4 }
                TButton {
                    text: qsTr("+ Bookmark")
                    enabled: Abs.online
                    onClicked: Abs.addBookmark(pop.player.itemId, pop.player.position,
                                               (pop.player.chapterTitle || pop.player.title) + " @ " + App.formatTime(pop.player.position))
                }
            }
            StackLayout {
                id: lists
                Layout.fillWidth: true
                Layout.fillHeight: true
            ListView {
                clip: true
                model: pop.player.chapters
                currentIndex: pop.player.chapterIndex
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    onClicked: pop.player.seekChapter(index)
                    contentItem: RowLayout {
                        Text { Layout.fillWidth: true; text: modelData.title; color: index === pop.player.chapterIndex ? Theme.accent : Theme.text; elide: Text.ElideRight }
                        Text { text: App.formatTime(modelData.end - modelData.start); color: Theme.textMuted }
                    }
                    background: Rectangle { radius: Theme.radiusSmall; color: parent.hovered ? Theme.surfaceAlt : "transparent" }
                }
            }
            ListView {
                id: marks
                clip: true
                property int revision: 0
                Connections { target: Abs; function onBookmarksChanged() { marks.revision++ } }
                model: marks.revision >= 0 && pop.player.itemId.length ? Abs.bookmarksFor(pop.player.itemId) : []
                delegate: ItemDelegate {
                    required property var modelData
                    width: ListView.view.width
                    onClicked: pop.player.seek(modelData.time)
                    contentItem: RowLayout {
                        Text { Layout.fillWidth: true; text: modelData.title; color: Theme.text; elide: Text.ElideRight }
                        Text { text: App.formatTime(modelData.time); color: Theme.textMuted }
                        IconButton { iconName: "x"; onClicked: Abs.removeBookmark(pop.player.itemId, modelData.time) }
                    }
                    background: Rectangle { radius: Theme.radiusSmall; color: parent.hovered ? Theme.surfaceAlt : "transparent" }
                }
                Text { anchors.centerIn: parent; visible: marks.count === 0; text: qsTr("No bookmarks yet"); color: Theme.textMuted }
            }
            ListView {
                id: queueList
                clip: true
                model: Queue.entries
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    onClicked: App.playQueuePosition(index)
                    contentItem: RowLayout {
                        Text { text: (index + 1) + "."; color: Theme.textMuted }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.title + (modelData.author ? " – " + modelData.author : "")
                            color: index === Queue.index ? Theme.accent : Theme.text
                            elide: Text.ElideRight
                        }
                        IconButton { iconName: "arrow-up"; visible: index > 0; onClicked: Queue.move(index, index - 1) }
                        IconButton { iconName: "x"; onClicked: Queue.removeAt(index) }
                    }
                    background: Rectangle { radius: Theme.radiusSmall; color: parent.hovered ? Theme.surfaceAlt : "transparent" }
                }
                Text { anchors.centerIn: parent; visible: queueList.count === 0; text: qsTr("Queue is empty"); color: Theme.textMuted }
            }
            TrimEditor {}
            ListView {
                id: lyricsView
                clip: true
                readonly property int current: Lyrics.lineAt(pop.player.position)
                onVisibleChanged: if (visible) Lyrics.fetch(pop.player.title, pop.player.author, pop.player.duration)
                Connections { target: Player; function onItemChanged() { if (lyricsView.visible) Lyrics.fetch(pop.player.title, pop.player.author, pop.player.duration) } }
                onCurrentChanged: if (current >= 0) positionViewAtIndex(current, ListView.Center)
                model: Lyrics.lines
                delegate: Text {
                    required property var modelData
                    required property int index
                    width: ListView.view.width
                    wrapMode: Text.Wrap
                    padding: Theme.spacing / 2
                    text: modelData.text || "♪"
                    color: index === lyricsView.current ? Theme.accent : Theme.text
                    opacity: lyricsView.current < 0 || index === lyricsView.current ? 1 : 0.6
                    font.pixelSize: index === lyricsView.current ? Theme.fontSize * 1.3 : Theme.fontSize * 1.1
                    font.bold: index === lyricsView.current
                    MouseArea { anchors.fill: parent; enabled: modelData.time >= 0; onClicked: pop.player.seek(modelData.time) }
                }
                Text { anchors.centerIn: parent; visible: lyricsView.count === 0; text: Lyrics.status; color: Theme.textMuted }
            }
            }
        }
    }
}
