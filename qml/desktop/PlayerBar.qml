// PlayerBar: the desktop's floating player. Left: cover, title, chapter. Center: transport
// (shuffle, previous, back, play, forward, next, repeat) over the seek bar with times.
// Right: speed, sleep timer, the Mixer, the text of a made audiobook and the now-playing button. Shows the focused channel.
// Previous/next step chapters in books with chapters and tracks in the queue otherwise. At Wide the
// "desk line" shows the current lyric or chapter; a thin wave band runs along the bottom edge.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: bar
    signal expand()
    readonly property bool chaptered: Player.chapters.length > 1
    readonly property bool music: Player.itemId.startsWith("nd:") || Player.itemId.startsWith("yt:")
    // Desk line (Wide): the current lyric for music, else the chapter, swapped in as it changes.
    readonly property bool deskLine: Ui.windowClass === "wide"
    readonly property bool lyricLine: deskLine && music && Lyrics.synced
    Connections {
        target: Player
        enabled: bar.deskLine && bar.music
        function onItemChanged() { Lyrics.fetch(Player.title, Player.author, Player.duration) }
    }
    onDeskLineChanged: if (deskLine && music) Lyrics.fetch(Player.title, Player.author, Player.duration)

    // Wave zone: a thin band along the bottom edge, under the controls and never behind text (V2).
    WaveZone {
        visible: on && (Theme.waveZone === "bar" || Theme.waveZone === "both")
        alert: Player.sleep.active
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: bar.radius; rightMargin: bar.radius }
        height: Theme.spacing * 1.2
        phase: 1.2
        opacity: 0.7
    }
    implicitHeight: 96
    radius: Theme.radiusLarge
    color: Theme.surface

    // Left: what's playing.
    RowLayout {
        anchors { left: parent.left; right: center.left; verticalCenter: parent.verticalCenter; leftMargin: Theme.spacing * 1.2; rightMargin: Theme.spacing * 2 }
        spacing: Theme.spacing * 1.2
        Cover {
            Layout.preferredWidth: 64
            Layout.preferredHeight: 64
            radius: Theme.radius
            source: Player.cover
            fallbackText: Player.title
            MouseArea { anchors.fill: parent; onClicked: bar.expand(); cursorShape: Qt.PointingHandCursor }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Heading { Layout.fillWidth: true; text: Player.title; font.pixelSize: Theme.fontSize * 1.5 }
            Text {
                Layout.fillWidth: true
                text: Player.chapterTitle.length && !bar.deskLine ? Player.chapterTitle : Player.author
                color: Theme.textMuted
                elide: Text.ElideRight
            }
        }
        LikeButton { itemId: Player.itemId }
    }

    // Center: transport and seek, centered on the bar.
    ColumnLayout {
        id: center
        anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: parent.verticalCenter }
        width: Math.min(460, bar.width * 0.42)
        spacing: 0
        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: Theme.spacing * 0.6
            IconButton { iconName: "shuffle"; toggle: true; active: Queue.shuffle; tip: qsTr("Shuffle"); onClicked: Queue.shuffle = !Queue.shuffle }
            IconButton {
                iconName: "skip-back"
                tip: bar.chaptered ? qsTr("Previous chapter") : qsTr("Previous")
                onClicked: bar.chaptered ? Player.previousChapter() : App.previousInQueue()
            }
            IconButton { iconName: "rotate-ccw"; tip: qsTr("Back %1 s").arg(Player.skipBackSeconds); onClicked: Player.skipBack() }
            IconButton { big: true; iconName: Player.playing ? "pause" : "play"; tip: Player.playing ? qsTr("Pause") : qsTr("Play"); onClicked: Player.toggle() }
            IconButton { iconName: "rotate-cw"; tip: qsTr("Forward %1 s").arg(Player.skipForwardSeconds); onClicked: Player.skipForward() }
            IconButton {
                iconName: "skip-forward"
                tip: bar.chaptered ? qsTr("Next chapter") : qsTr("Next")
                onClicked: bar.chaptered ? Player.nextChapter() : App.nextInQueue()
            }
            IconButton {
                iconName: Queue.repeat === "one" ? "repeat-1" : "repeat"
                toggle: true
                active: Queue.repeat !== "off"
                tip: Queue.repeat === "off" ? qsTr("Repeat: off") : Queue.repeat === "all" ? qsTr("Repeat: all") : qsTr("Repeat: one")
                onClicked: Queue.cycleRepeat()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            Text { text: App.formatTime(seek.value); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.8 }
            Seekbar {
                id: seek
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, Player.duration)
                value: pressed ? value : Player.position
                onMoved: Player.seek(value)
            }
            Text {
                text: Player.waiting ? qsTr("Being made…") : Player.buffering ? qsTr("Loading…") : "-" + App.formatTime((Player.duration - seek.value) / Player.rate)
                color: Theme.textMuted
                font.pixelSize: Theme.fontSize * 0.8
            }
        }
    }

    Swap {
        visible: bar.deskLine
        anchors { left: center.right; right: rightGroup.left; verticalCenter: parent.verticalCenter; leftMargin: Theme.spacing * 2; rightMargin: Theme.spacing * 2 }
        height: Theme.fontSize * 1.6
        horizontalAlignment: Text.AlignHCenter
        color: Theme.accent
        font: Qt.font({ family: Theme.displayFamily, pixelSize: Theme.fontSize * 1.3 })
        text: bar.lyricLine ? ((Lyrics.lines[Lyrics.lineAt(Player.position)] || {}).text || "") : Player.chapterTitle
    }

    // Right: speed, sleep, expand.
    RowLayout {
        id: rightGroup
        anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: Theme.spacing * 1.2 }
        spacing: Theme.spacing * 0.4
        AbstractButton {
            id: speed
            implicitWidth: speedText.implicitWidth + Theme.spacing * 1.6
            implicitHeight: 30
            hoverEnabled: true
            onClicked: bar.expand()
            ToolTip.visible: hovered
            ToolTip.delay: 600
            ToolTip.text: qsTr("Playback speed")
            contentItem: Text {
                id: speedText
                text: Player.rate.toFixed(2).replace(/0$/, "") + "x"
                color: Math.abs(Player.rate - 1) > 0.01 ? Theme.accent : Theme.text
                font.family: Theme.displayFamily
                font.pixelSize: Theme.fontSize * 1.25
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle { radius: Ui.pill(height); color: "transparent"; border.color: speed.hovered ? Theme.accent : Theme.border }
        }
        IconButton { iconName: "moon"; toggle: true; active: Player.sleep.active; tip: qsTr("Sleep timer"); onClicked: bar.expand() }
        IconButton { iconName: "sliders-vertical"; toggle: true; active: Mixer.both; tip: qsTr("Mixer"); onClicked: Nav.openMixer() }
        IconButton {
            visible: !bar.music && ReadAlong.available
            iconName: "captions"
            tip: qsTr("Read along")
            Accessible.name: tip
            onClicked: { ReadAlong.shown = true; bar.expand() }   // Now playing covers the bar, and has the tabs to leave it
        }
        IconButton { iconName: "maximize-2"; tip: qsTr("Now playing"); onClicked: bar.expand() }
    }
    // Playback starts: the bar floods for two frames (Signal, effects.flood).
    Flood { id: flood }
    Connections { target: Player; function onPlayingChanged() { if (Player.playing) flood.fire() } }
}
