// Disc: round cover art that spins like a CD while playing, with a center hole.
// Used by the mini player when the theme enables "discCover".
import QtQuick
import Tympanicz

Cover {
    id: disc
    property bool spinning: false
    radius: width / 2
    layer.enabled: Theme.glow > 0
    layer.effect: GlowEffect {}

    NumberAnimation on rotation {
        from: 0; to: 360
        duration: Motion.ms(9000)   // one turn per 9 s; constant speed (M5)
        loops: Animation.Infinite
        running: disc.visible && !Motion.reduce   // M3: the disc stops with reduced motion
        paused: running && !disc.spinning   // setting paused while stopped logs a warning
    }
    Rectangle {   // rim, drawn over the art
        anchors.fill: parent
        radius: width / 2
        color: "transparent"
        border.color: Theme.waveLight
        border.width: 2
    }
    Rectangle {
        anchors.centerIn: parent
        width: parent.width * 0.2
        height: width
        radius: width / 2
        color: Theme.background
        border.color: Theme.waveLight
        border.width: 2
    }
}
