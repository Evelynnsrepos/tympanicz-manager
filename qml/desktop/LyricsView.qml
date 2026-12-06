// LyricsView: synced lyrics for the playing song. The current line fills left to right as it is
// sung (constant speed, law M5) and stays centred; tapping a line seeks there. Fetches only while
// shown (law R3).
import QtQuick
import QtQuick.Controls
import Tympanicz

ListView {
    id: view
    property var player: Player
    readonly property int current: visible ? Lyrics.lineAt(player.position) : -1
    clip: true
    spacing: Theme.spacing * 0.4
    model: Lyrics.lines
    onVisibleChanged: if (visible) Lyrics.fetch(player.title, player.author, player.duration)
    Connections {
        target: view.player
        function onItemChanged() { if (view.visible) Lyrics.fetch(view.player.title, view.player.author, view.player.duration) }
    }
    onCurrentChanged: if (current >= 0) positionViewAtIndex(current, ListView.Center)
    ScrollBar.vertical: ScrollBar {}

    // How far through line i the song is (0..1); a line ends where the next starts.
    function fill(i) {
        const lines = Lyrics.lines
        if (i < 0 || i >= lines.length) return 0
        const start = lines[i].time, end = i + 1 < lines.length ? lines[i + 1].time : player.duration
        return Math.max(0, Math.min(1, (player.position - start) / Math.max(0.1, end - start)))
    }

    delegate: Item {
        id: line
        required property var modelData
        required property int index
        readonly property bool now: index === view.current
        width: ListView.view.width
        height: base.implicitHeight + Theme.spacing * 0.6
        opacity: view.current < 0 || now || index > view.current ? 1 : 0.55

        Text {
            id: base
            width: parent.width
            wrapMode: Text.Wrap
            text: line.modelData.text || "♪"
            color: line.now ? Theme.text : Theme.textMuted
            font.family: Theme.displayFamily
            font.pixelSize: Theme.fontSize * 1.6
        }
        // The sung part: the same text in the accent, clipped to the fill.
        Item {
            visible: line.now
            width: base.width * view.fill(line.index)
            height: base.height
            clip: true
            Text {
                width: base.width
                wrapMode: Text.Wrap
                text: base.text
                color: Theme.accent
                font: base.font
            }
        }
        TapHandler { enabled: line.modelData.time >= 0; onTapped: view.player.seek(line.modelData.time) }
    }
    Text {
        anchors.centerIn: parent
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        visible: view.count === 0
        text: Lyrics.status.length ? Lyrics.status : qsTr("No lyrics found")
        color: Theme.textMuted
    }
}
