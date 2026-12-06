// Wipe: reveals (shown: true) or erases its content behind a travelling edge that starts at
// `edge` (top, bottom, left, right). The content itself does not move. Reduced motion: a fade.
// Signal motion: no edge; accent blocks fill the area at random, the content swaps under them, and
// the blocks clear again (BlockWipe), in hard steps.
import QtQuick
import Tympanicz

Item {
    id: wipe
    property bool shown: true
    property string edge: "top"
    property int duration: Motion.durShort
    default property alias content: holder.data
    readonly property bool vertical: edge === "top" || edge === "bottom"

    property real progress: shown ? 1 : 0
    Behavior on progress {
        enabled: !Motion.reduce
        NumberAnimation { duration: wipe.duration * (Motion.signal ? 2 : 1)
                          easing.type: Motion.signal ? Easing.Linear : wipe.shown ? Motion.ease : Motion.easeIn }
    }
    opacity: Motion.reduce ? (shown ? 1 : 0) : 1
    Behavior on opacity { enabled: Motion.reduce; NumberAnimation { duration: Motion.durShort } }
    visible: Motion.reduce ? opacity > 0 : progress > 0

    Item {
        id: clipper
        readonly property real f: Motion.reduce ? 1 : Motion.signal ? (wipe.progress >= 0.5 ? 1 : 0) : wipe.progress
        clip: true
        x: wipe.edge === "right" ? wipe.width * (1 - f) : 0
        y: wipe.edge === "bottom" ? wipe.height * (1 - f) : 0
        width: wipe.vertical ? wipe.width : wipe.width * f
        height: wipe.vertical ? wipe.height * f : wipe.height
        Item { id: holder; x: -clipper.x; y: -clipper.y; width: wipe.width; height: wipe.height }
    }
    BlockWipe {
        visible: Motion.signal && !Motion.reduce
        anchors.fill: parent
        // Fill on the first half, clear on the second, in eighths.
        cover: Math.round((wipe.progress < 0.5 ? wipe.progress * 2 : (1 - wipe.progress) * 2) * 8) / 8
    }
}
