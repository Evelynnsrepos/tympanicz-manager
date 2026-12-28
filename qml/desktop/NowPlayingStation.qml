// NowPlayingStation: the desktop's south station (docs/UI-PLAN.md §4, fixes P2). Left: channel
// tabs (two channels), cover with glow, title, author and chapter, the wavy seek with a bookmark
// button, transport, then speed, sleep and volume as Level meters. Right: NowPlayingPanel (lyrics
// for music, chapters for books, plus bookmarks, up next and trims). A huge outlined station name
// is cropped by the bottom edge. Shows the focused channel.
import QtQuick
import Tympanicz

Rectangle {
    id: station
    property var player: Player
    signal openDetails(string itemId)
    readonly property bool chaptered: player.chapters.length > 1
    readonly property bool music: player.itemId.startsWith("nd:") || player.itemId.startsWith("yt:")
    readonly property real leftWidth: Math.min(420, width * 0.42)
    color: "transparent"   // the window backdrop shows through, as on the pages

    StationTitle { text: qsTr("Now playing") }
    TapHandler {}   // nothing under the station takes clicks

    Flickable {
        id: left
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: Theme.spacing * 3 }
        width: station.leftWidth
        contentHeight: col.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: col
            width: left.width
            spacing: Theme.spacing

            ChannelTabs { width: parent.width }
            RingCover {
                readonly property real side: Math.min(parent.width, station.height * (Theme.ring ? 0.5 : 0.42))
                anchors.horizontalCenter: parent.horizontalCenter
                width: side
                height: side
                player: station.player
            }
            Swap {
                width: parent.width
                height: Theme.fontSize * 2.8
                text: station.player.title
                font: Qt.font({ family: Theme.displayFamily, pixelSize: Theme.fontSize * 2.5, capitalization: Font.AllUppercase, letterSpacing: 1.5 })
            }
            Text {
                width: parent.width
                text: station.player.author + (station.player.chapterTitle ? " · " + station.player.chapterTitle : "")
                color: Theme.textMuted
                elide: Text.ElideRight
                TapHandler { enabled: !station.music; onTapped: station.openDetails(station.player.itemId) }
            }
            Row {
                width: parent.width
                spacing: Theme.spacing * 0.5
                Seekbar {
                    id: seek
                    width: parent.width - mark.width - parent.spacing
                    anchors.verticalCenter: parent.verticalCenter
                    wavy: true
                    from: station.chaptered ? station.player.chapterStart : 0
                    to: station.chaptered ? Math.max(station.player.chapterStart + 1, station.player.chapterEnd) : Math.max(1, station.player.duration)
                    value: pressed ? value : station.player.position
                    onMoved: station.player.seek(value)
                    Accessible.name: qsTr("Position")
                }
                IconButton {
                    id: mark
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !station.music
                    enabled: Abs.online
                    iconName: "bookmark-plus"
                    tip: qsTr("Add bookmark")
                    Accessible.name: tip
                    onClicked: Abs.addBookmark(station.player.itemId, station.player.position,
                                               (station.player.chapterTitle || station.player.title) + " @ " + App.formatTime(station.player.position))
                }
            }
            Item {
                width: parent.width
                height: posText.implicitHeight
                Text { id: posText; text: App.formatTime(seek.value - seek.from); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85 }
                Text { anchors.right: parent.right; text: "-" + App.formatTime((seek.to - seek.value) / station.player.rate); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85 }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.spacing
                IconButton { iconName: "skip-back"; tip: station.chaptered ? qsTr("Previous chapter") : qsTr("Previous"); Accessible.name: tip
                             onClicked: station.chaptered ? station.player.previousChapter() : App.previousInQueue() }
                IconButton { iconName: "rotate-ccw"; tip: qsTr("Back %1 s").arg(station.player.skipBackSeconds); Accessible.name: tip; onClicked: station.player.skipBack() }
                IconButton { big: true; implicitWidth: 64; iconSize: 26; iconName: station.player.playing ? "pause" : "play"
                             tip: station.player.playing ? qsTr("Pause") : qsTr("Play"); Accessible.name: tip; onClicked: station.player.toggle() }
                IconButton { iconName: "rotate-cw"; tip: qsTr("Forward %1 s").arg(station.player.skipForwardSeconds); Accessible.name: tip; onClicked: station.player.skipForward() }
                IconButton { iconName: "skip-forward"; tip: station.chaptered ? qsTr("Next chapter") : qsTr("Next"); Accessible.name: tip
                             onClicked: station.chaptered ? station.player.nextChapter() : App.nextInQueue() }
            }
            SpeedControl { width: parent.width; player: station.player }
            SleepControl { width: parent.width; player: station.player }
            Row {
                width: parent.width
                spacing: Theme.spacing
                Heading { id: volLabel; level: 3; text: qsTr("Volume"); anchors.verticalCenter: parent.verticalCenter }
                VolumeLevel {
                    width: parent.width - volLabel.width - volText.width - mixer.width - parent.spacing * 3
                    player: station.player
                }
                Text {
                    id: volText
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.fontSize * 3.2   // fixed, so the level doesn't move under the pointer
                    horizontalAlignment: Text.AlignRight
                    text: Math.round(station.player.volumeLevel * 100) + " %"
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSize * 0.85
                }
                IconButton { id: mixer; anchors.verticalCenter: parent.verticalCenter; iconName: "sliders-vertical"; tip: qsTr("Mixer"); Accessible.name: tip; onClicked: Nav.openMixer() }
            }
        }
    }

    NowPlayingPanel {
        anchors { left: left.right; right: parent.right; top: parent.top; bottom: parent.bottom
                  leftMargin: Theme.spacing * 4; rightMargin: Theme.spacing * 3; bottomMargin: Theme.spacing * 3
                  topMargin: station.height / 5 + Theme.spacing * 4 }   // below the parked page card (Stage)
        player: station.player
    }
}
