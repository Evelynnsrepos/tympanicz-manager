// MiniPlayer: the phone's player above the navigation (docs/ui/CHANNELS.md §3). One channel: the
// disc pill (cover or spinning disc, title, chapter, skip back, play/pause). Both channels: one
// card with two rows, the focused channel on top; the second row has its kind icon, a title that
// brings it to the front (the rows trade places), a small volume meter that opens the Mixer, and
// its own play/pause. Tap the top row or swipe up: Now playing. Long-press: Mixer. Swipe the top
// row sideways: skip. Swipe a row down: stop that channel, with Undo.
import QtQuick
import QtQuick.Controls
import Tympanicz

Rectangle {
    id: mini
    signal expand()
    readonly property real frontHeight: Ui.low ? 54 : 64
    readonly property real backHeight: 40
    property real second: Mixer.both ? backHeight : 0   // the second row grows in; turning the phone doesn't animate
    implicitHeight: frontHeight + second
    radius: Theme.discCover && !Mixer.both ? height / 2 : Theme.radius   // pill when the disc style is on
    color: Theme.surface
    border.color: Theme.border
    clip: true
    Behavior on second { enabled: !Motion.reduce; NumberAnimation { duration: Motion.durShort; easing.type: Motion.ease } }

    function stop(p) {
        const was = { itemId: p.itemId, episodeId: p.episodeId, title: p.title }
        p.unload()
        // shortcut: Undo restarts music from the start (books resume from saved progress); keep the
        // position in the engine once undo is needed for music too.
        Nav.toast(qsTr("Stopped %1").arg(was.title), qsTr("Undo"), () => App.playItem(was.itemId, was.episodeId))
    }

    // Long-press anywhere opens the Mixer (works with one channel too, for volume and ducking).
    TapHandler { onLongPressed: Nav.openMixer() }

    component ChannelRow: Item {
        id: row
        property var player
        property bool isMusic: false
        readonly property bool front: (Mixer.focus === "music") === isMusic
        visible: player.loaded
        width: mini.width
        height: front ? mini.frontHeight : mini.backHeight
        y: front ? 0 : mini.frontHeight
        Behavior on y { enabled: !Motion.reduce; NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }

        // Top row: tap opens Now playing; swipe up opens it too, sideways skips, down stops.
        TapHandler { enabled: row.front; onTapped: mini.expand() }
        DragHandler {
            target: null
            margin: -24   // keep clear of the screen-edge gestures
            onActiveChanged: {
                if (active)
                    return
                const t = translation
                if (row.front && t.y < -40 && Math.abs(t.y) > Math.abs(t.x)) mini.expand()
                else if (t.y > 40 && Math.abs(t.y) > Math.abs(t.x)) mini.stop(row.player)
                else if (row.front && t.x > 60) row.player.skipBack()
                else if (row.front && t.x < -60) row.player.skipForward()
            }
        }

        // Front layout: disc or cover, title and chapter, skip back, play/pause.
        Row {
            visible: row.front
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.spacing }
            spacing: Theme.spacing
            Item {
                id: picture
                width: mini.frontHeight - 12; height: width
                anchors.verticalCenter: parent.verticalCenter
                Cover { visible: !Theme.discCover; anchors.centerIn: parent; width: parent.width - 4; height: width; source: row.player.cover; fallbackText: row.player.title }
                Disc { visible: Theme.discCover; anchors.fill: parent; source: row.player.cover; fallbackText: row.player.title; spinning: row.player.playing }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - picture.width - back.width - toggle.width - parent.spacing * 3
                Heading { width: parent.width; text: row.player.title; font.pixelSize: Theme.fontSize * (Ui.low ? 1.15 : 1.35); elide: Text.ElideRight }
                Text {
                    width: parent.width
                    text: (row.player.chapterTitle || row.player.author)
                          + (row.player.sleep.active ? " · " + (row.player.sleep.endOfChapter ? qsTr("sleep at chapter end") : App.formatTime(row.player.sleep.remaining)) : "")
                    color: Theme.textMuted
                    elide: Text.ElideRight
                }
            }
            IconButton { id: back; anchors.verticalCenter: parent.verticalCenter; iconName: "rotate-ccw"; tip: qsTr("Back %1 s").arg(row.player.skipBackSeconds); Accessible.name: tip; onClicked: row.player.skipBack() }
            IconButton { id: toggle; anchors.verticalCenter: parent.verticalCenter; big: true; implicitWidth: picture.width; iconName: row.player.playing ? "pause" : "play"
                         tip: row.player.playing ? qsTr("Pause") : qsTr("Play"); Accessible.name: tip; onClicked: row.player.toggle() }
        }

        // Back layout: kind icon, title (tap: bring to front), small volume meter, play/pause.
        Row {
            visible: !row.front
            anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: Theme.spacing * 1.5; rightMargin: Theme.spacing }
            spacing: Theme.spacing
            Icon { anchors.verticalCenter: parent.verticalCenter; name: row.isMusic ? "music" : "book-headphones"; color: Theme.accent; size: 16 }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - 16 - meter.width - smallToggle.width - parent.spacing * 3
                text: row.player.title + (row.player.author ? " · " + row.player.author : "")
                color: Theme.text
                elide: Text.ElideRight
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Bring %1 to the front").arg(row.player.title)
                TapHandler { onTapped: Mixer.focus = row.isMusic ? "music" : "speech" }
            }
            Item {
                id: meter
                anchors.verticalCenter: parent.verticalCenter
                width: 64
                height: Ui.touchMin
                VolumeLevel {   // display only: tapping it opens the Mixer
                    anchors.fill: parent
                    enabled: false
                    segments: 6
                    player: row.player
                }
                TapHandler { onTapped: Nav.openMixer() }
            }
            IconButton { id: smallToggle; anchors.verticalCenter: parent.verticalCenter; iconName: row.player.playing ? "pause" : "play"
                         tip: row.player.playing ? qsTr("Pause") : qsTr("Play"); Accessible.name: tip; onClicked: row.player.toggle() }
        }
    }

    ChannelRow { player: Mixer.speech }
    ChannelRow { player: Mixer.music; isMusic: true }

    // Line between the rows, and the focused channel's progress along the top row's bottom edge.
    Rectangle {
        visible: Mixer.both
        x: Theme.spacing; y: mini.frontHeight
        width: mini.width - Theme.spacing * 2; height: 1
        color: Theme.border
    }
    Rectangle {
        id: track
        x: mini.radius; y: mini.frontHeight - (Ui.low ? 4 : 7)
        width: mini.width - mini.radius * 2
        height: 3
        radius: 1.5
        color: Theme.border
        Rectangle {
            width: track.width * Player.position / Math.max(1, Player.duration)
            height: parent.height
            radius: 1.5
            color: Theme.accent
        }
    }
    // Playback starts: the card floods for two frames (Signal, effects.flood).
    Flood { id: flood }
    Connections { target: Player; function onPlayingChanged() { if (Player.playing) flood.fire() } }
}
