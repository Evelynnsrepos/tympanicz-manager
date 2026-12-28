// NowPlayingSheet: the phone's Now playing station (UI-PLAN §5, fixes P3): a full-screen sheet
// rising from the mini player. Cover, title, author and chapter in the theme fonts, the wavy seek,
// Lucide transport, then round buttons (speed, sleep, mix, more) that open small sheets, one that puts a made
// audiobook's text in place of the cover, and
// the handle row that opens the lists. Upright the cover takes all the height the controls leave; held sideways the
// cover (or text) stands on the left and the controls on the right. Swipe down or Back closes it. With two channels the
// channel tabs at the top (or a sideways swipe on the cover) switch which one it shows.
import QtQuick
import QtQuick.Controls
import Tympanicz

Popup {
    id: sheet
    property var player: Player
    signal openDetails(string itemId)
    readonly property bool chaptered: player.chapters.length > 1
    readonly property bool hasText: ReadAlong.available && !player.itemId.startsWith("nd:") && !player.itemId.startsWith("yt:")
    readonly property bool reading: hasText && ReadAlong.shown
    readonly property bool sideways: width > height
    readonly property real gap: Theme.spacing * (Ui.low ? 0.6 : 1)

    parent: Overlay.overlay
    width: parent.width
    height: parent.height
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    leftPadding: Ui.margin + Ui.safe.left
    rightPadding: Ui.margin + Ui.safe.right
    topPadding: Theme.spacing * (Ui.low ? 0.5 : 1) + Ui.safe.top
    bottomPadding: Theme.spacing * (Ui.low ? 0.8 : 1.5) + Ui.safe.bottom
    enter: Transition {
        NumberAnimation { property: Motion.reduce ? "opacity" : "y"; from: Motion.reduce ? 0 : sheet.parent.height; to: Motion.reduce ? 1 : 0
                          duration: Motion.durMedium; easing.type: Motion.ease }
    }
    exit: Transition {
        NumberAnimation { property: Motion.reduce ? "opacity" : "y"; to: Motion.reduce ? 0 : sheet.parent.height
                          duration: Motion.durMedium; easing.type: Motion.easeIn }
    }
    background: Rectangle {
        color: Theme.background
        clip: true
        StationTitle { text: qsTr("Now playing"); sizeFactor: 0.6 }
    }

    component RoundButton: Column {
        id: rb
        property string iconName
        property string label
        property bool on: false
        signal clicked()
        width: Ui.touchMin + 8
        spacing: Theme.spacing * 0.3
        IconButton {
            anchors.horizontalCenter: parent.horizontalCenter
            implicitWidth: Ui.touchMin + 8
            iconName: rb.iconName
            toggle: rb.on
            tip: rb.label
            Accessible.name: rb.label
            onClicked: rb.clicked()
            background: Rectangle { radius: Ui.pill(width); color: Theme.surfaceAlt; border.color: rb.on ? Theme.accent : Theme.border }
        }
        Text { anchors.horizontalCenter: parent.horizontalCenter; width: Math.min(implicitWidth, rb.width + Theme.spacing); elide: Text.ElideRight; text: rb.label; color: rb.on ? Theme.accent : Theme.textMuted; font.pixelSize: Theme.fontSize * 0.8 }
    }

    contentItem: Item {
        id: room
        Item {   // collapse arrow, then the channel tabs while two channels are loaded
            id: bar
            width: stage.width
            height: Ui.touchMin
            IconButton { id: collapse; anchors.verticalCenter: parent.verticalCenter; iconName: "chevron-down"; tip: qsTr("Close"); Accessible.name: tip; onClicked: sheet.close() }
            ChannelTabs { anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: Math.min(implicitWidth, parent.width - collapse.width - Theme.spacing) }
        }
        Item {   // the cover or the text: all the room the controls leave
            id: stage
            y: bar.height + sheet.gap
            width: !sheet.sideways ? parent.width : sheet.reading ? parent.width * 0.5 : Math.min(room.height - y, parent.width * 0.45)
            height: sheet.sideways ? room.height - y : controls.y - y - sheet.gap
            ReadAlongView { id: words; visible: sheet.reading; anchors.fill: parent }
            RingCover {
                id: art
                visible: !sheet.reading
                anchors.centerIn: parent
                width: Math.min(parent.width, parent.height)
                height: width
                player: sheet.player
                // Double-tap the left or right half to skip back or forward (buttons below, law N6).
                TapHandler {
                    onDoubleTapped: (ep) => ep.position.x < art.width / 2 ? sheet.player.skipBack() : sheet.player.skipForward()
                }
                // Swipe sideways on the cover: show the other channel (a swap, CHANNELS.md §3).
                DragHandler {
                    target: null
                    yAxis.enabled: false
                    enabled: Mixer.both
                    onActiveChanged: if (!active && Math.abs(translation.x) > 60) Mixer.swapFocus()
                }
            }
        }
        Column {
            id: controls
            x: sheet.sideways ? stage.width + Theme.spacing * 2.5 : 0
            y: sheet.sideways ? Math.max(0, (handle.y - height) / 2) : handle.y - height - sheet.gap
            width: parent.width - x
            spacing: sheet.gap

            Column {
                width: parent.width
                Swap {
                    width: parent.width
                    height: Theme.fontSize * 2.4
                    text: sheet.player.title
                    font: Qt.font({ family: Theme.displayFamily, pixelSize: Theme.fontSize * 2.2, capitalization: Font.AllUppercase, letterSpacing: 1.5 })
                }
                Text { width: parent.width; text: sheet.player.author; color: Theme.textMuted; elide: Text.ElideRight }
                Swap { width: parent.width; height: Theme.fontSize * 1.4; text: sheet.player.chapterTitle; color: Theme.accent; visible: text.length > 0 }
            }
            Seekbar {
                id: seek
                width: parent.width
                wavy: true
                from: sheet.chaptered ? sheet.player.chapterStart : 0
                to: sheet.chaptered ? Math.max(sheet.player.chapterStart + 1, sheet.player.chapterEnd) : Math.max(1, sheet.player.duration)
                value: pressed ? value : sheet.player.position
                onMoved: sheet.player.seek(value)
                Accessible.name: qsTr("Position")
            }
            Item {
                width: parent.width
                height: posText.implicitHeight
                Text { id: posText; text: App.formatTime(seek.value - seek.from); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85 }
                Text { anchors.right: parent.right; text: sheet.player.buffering ? qsTr("Loading…") : "-" + App.formatTime((seek.to - seek.value) / sheet.player.rate); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85 }
            }
            Row {   // spread over the width, for the thumb
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Math.max(0, Math.min(Theme.spacing * 2.5, (parent.width - 4 * Ui.touchMin - 72) / 4))
                component Key: IconButton { anchors.verticalCenter: parent.verticalCenter; implicitWidth: Ui.touchMin; iconSize: 24; Accessible.name: tip }
                Key { iconName: "skip-back"; tip: sheet.chaptered ? qsTr("Previous chapter") : qsTr("Previous")
                      onClicked: sheet.chaptered ? sheet.player.previousChapter() : App.previousInQueue() }
                Key { iconName: "rotate-ccw"; tip: qsTr("Back %1 s").arg(sheet.player.skipBackSeconds); onClicked: sheet.player.skipBack() }
                Key { big: true; implicitWidth: Ui.low ? 64 : 72; iconSize: 28; iconName: sheet.player.playing ? "pause" : "play"
                      tip: sheet.player.playing ? qsTr("Pause") : qsTr("Play"); onClicked: sheet.player.toggle() }
                Key { iconName: "rotate-cw"; tip: qsTr("Forward %1 s").arg(sheet.player.skipForwardSeconds); onClicked: sheet.player.skipForward() }
                Key { iconName: "skip-forward"; tip: sheet.chaptered ? qsTr("Next chapter") : qsTr("Next")
                      onClicked: sheet.chaptered ? sheet.player.nextChapter() : App.nextInQueue() }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Math.max(0, Math.min(Theme.spacing * 2.5, (parent.width - visibleChildren.length * (Ui.touchMin + 8)) / Math.max(1, visibleChildren.length - 1)))
                RoundButton { id: like; readonly property bool liked: Navidrome.likedCount >= 0 && Navidrome.isLiked(sheet.player.itemId)
                              visible: sheet.player.itemId.startsWith("nd:"); iconName: "heart"; label: qsTr("Like"); on: liked; onClicked: Navidrome.setLiked(sheet.player.itemId, !liked) }
                RoundButton { visible: sheet.hasText; iconName: "captions"; label: qsTr("Text"); on: ReadAlong.shown; onClicked: ReadAlong.shown = !ReadAlong.shown }
                RoundButton { iconName: "gauge"; label: sheet.player.rate.toFixed(2).replace(/0$/, "") + "×"; on: Math.abs(sheet.player.rate - 1) > 0.01; onClicked: speedSheet.open() }
                RoundButton { iconName: "moon"; on: sheet.player.sleep.active; onClicked: sleepSheet.open()
                              label: !sheet.player.sleep.active ? qsTr("Sleep") : sheet.player.sleep.endOfChapter ? qsTr("Chapter") : App.formatTime(sheet.player.sleep.remaining) }
                RoundButton { iconName: "sliders-vertical"; label: qsTr("Mix"); on: Mixer.both; onClicked: Nav.openMixer() }
                RoundButton { iconName: "ellipsis"; label: qsTr("More"); onClicked: moreSheet.open() }
            }
        }

        // Handle row: opens the lists (tap, or swipe up on it; never from the screen edge).
        Item {
            id: handle
            x: controls.x
            y: room.height - height
            width: controls.width
            height: Ui.low ? 32 : Ui.touchMin
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 40; height: 4; radius: 2; color: Theme.border }
            Heading {
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom }
                level: 3
                text: (sheet.player.itemId.startsWith("nd:") || sheet.player.itemId.startsWith("yt:")) ? qsTr("Lyrics · Up next") : qsTr("Chapters · Up next · Bookmarks")
            }
            TapHandler { onTapped: listsSheet.open() }
            DragHandler { target: null; xAxis.enabled: false; onActiveChanged: if (!active && translation.y < -40) listsSheet.open() }
        }

        // Swipe down on the upper half closes the station.
        DragHandler {
            target: null
            xAxis.enabled: false
            enabled: !seek.pressed && !words.touched
            onActiveChanged: if (!active && translation.y > 100) sheet.close()
        }
    }

    TaskSheet { id: speedSheet; title: qsTr("Speed"); SpeedControl { width: parent.width; player: sheet.player } }
    TaskSheet { id: sleepSheet; title: qsTr("Sleep timer"); SleepControl { width: parent.width; player: sheet.player } }
    ListsSheet { id: listsSheet; player: sheet.player }
    TaskSheet {
        id: moreSheet
        title: sheet.player.title
        Column {
            width: parent.width
            component Action: ItemDelegate {
                property string iconName
                width: parent.width
                height: Ui.touchMin + 4
                contentItem: Row {
                    spacing: Theme.spacing
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: parent.parent.iconName; color: Theme.accent }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: parent.parent.text; color: Theme.text }
                }
                background: Rectangle { radius: Theme.radiusSmall; color: parent.down ? Theme.surfaceAlt : "transparent" }
            }
            Action {
                iconName: "bookmark-plus"; text: qsTr("Add bookmark"); visible: Abs.online && !sheet.player.itemId.startsWith("nd:") && !sheet.player.itemId.startsWith("yt:")
                onClicked: { Abs.addBookmark(sheet.player.itemId, sheet.player.position, (sheet.player.chapterTitle || sheet.player.title) + " @ " + App.formatTime(sheet.player.position)); moreSheet.close() }
            }
            Action { iconName: "monitor-speaker"; text: qsTr("Play on another device"); onClicked: { moreSheet.close(); Nav.devices() } }
            Action { iconName: "scissors"; text: qsTr("Edit trims"); onClicked: { moreSheet.close(); listsSheet.openOn("trims") } }
            Action { iconName: "info"; text: qsTr("Details"); visible: !sheet.player.itemId.startsWith("nd:") && !sheet.player.itemId.startsWith("yt:")
                     onClicked: { moreSheet.close(); sheet.openDetails(sheet.player.itemId) } }
            Action { iconName: "square"; text: qsTr("Stop"); onClicked: { moreSheet.close(); sheet.close(); sheet.player.unload() } }
        }
    }
}
