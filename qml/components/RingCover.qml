// RingCover: cover art for the playing item. With the theme's effects.ring (Signal) the cover sits
// inside a SegmentRing that counts book progress and marks chapters; otherwise it is a plain Cover
// with the theme's glow.
import QtQuick
import Tympanicz

Item {
    id: rc
    property var player
    readonly property real bookFrac: player && player.duration > 0 ? player.position / player.duration : 0
    readonly property var chapterTicks: player && player.duration > 0 && player.chapters.length > 1
                                        ? player.chapters.slice(1).map(c => c.start / player.duration) : []

    SegmentRing {
        anchors.fill: parent
        visible: Theme.ring
        frac: rc.bookFrac
        ticks: rc.chapterTicks
        spinning: rc.player ? rc.player.playing : false
    }
    Cover {
        readonly property real side: Theme.ring ? rc.width * 0.52 : rc.width
        anchors.centerIn: parent
        width: side
        height: side
        radius: Theme.radiusLarge
        layer.enabled: Theme.glow > 0 && !Theme.ring
        layer.effect: GlowEffect {}
        source: rc.player ? rc.player.cover : ""
        fallbackText: rc.player ? rc.player.title : ""
    }
}
