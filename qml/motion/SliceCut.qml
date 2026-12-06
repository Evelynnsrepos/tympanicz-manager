// SliceCut: Signal's page change (docs/ui/SIGNAL.md §2). When `trigger` changes, the content is
// shown as three horizontal bands that jump sideways over four hard frames, then it cuts to rest.
// Only with Signal motion; never with reduced motion or with Flashes off. At most one cut a second.
import QtQuick
import Tympanicz

Item {
    id: cut
    property var trigger
    default property alias content: holder.data
    property int frame: 4                       // 0..3 while cutting, 4 at rest
    property real lastCut: 0
    readonly property bool cutting: frame < 4
    // Band offsets per frame, as fractions of the width: [top, middle, bottom].
    readonly property var offsets: [[0.03, -0.05, 0.015], [-0.025, 0.03, -0.01], [0.012, -0.008, 0.005], [0, 0, 0]]

    onTriggerChanged: {
        const now = Date.now()
        if (!Motion.signal || Motion.reduce || !Theme.flashesSetting || !visible || now - lastCut < 1000)
            return
        lastCut = now
        frame = 0
        frames.restart()
    }
    Timer {
        id: frames
        interval: Motion.ms(40)
        repeat: true
        onTriggered: { cut.frame += 1; if (cut.frame >= 4) stop() }
    }

    Item { id: holder; anchors.fill: parent }
    Repeater {
        model: cut.cutting ? 3 : 0
        ShaderEffectSource {
            required property int index
            readonly property real bandH: cut.height / 3
            sourceItem: holder
            hideSource: true
            live: true
            sourceRect: Qt.rect(0, index * bandH, cut.width, bandH)
            x: cut.frame < 4 ? cut.offsets[cut.frame][index] * cut.width : 0
            y: index * bandH
            width: cut.width
            height: bandH
        }
    }
    // One frame of accentAlt over the middle band, the tear's colour fringe.
    Rectangle {
        visible: cut.frame === 0
        y: cut.height / 3
        width: cut.width
        height: cut.height / 3
        color: Theme.accentAlt
        opacity: 0.25
    }
}
