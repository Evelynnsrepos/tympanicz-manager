// Wipe: reveals (shown: true) or erases its content behind a travelling edge that starts at
// `edge` (top, bottom, left, right). The content itself does not move. Reduced motion: a fade.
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
        NumberAnimation { duration: wipe.duration; easing.type: wipe.shown ? Motion.ease : Motion.easeIn }
    }
    opacity: Motion.reduce ? (shown ? 1 : 0) : 1
    Behavior on opacity { enabled: Motion.reduce; NumberAnimation { duration: Motion.durShort } }
    visible: Motion.reduce ? opacity > 0 : progress > 0

    Item {
        id: clipper
        readonly property real f: Motion.reduce ? 1 : wipe.progress
        clip: true
        x: wipe.edge === "right" ? wipe.width * (1 - f) : 0
        y: wipe.edge === "bottom" ? wipe.height * (1 - f) : 0
        width: wipe.vertical ? wipe.width : wipe.width * f
        height: wipe.vertical ? wipe.height * f : wipe.height
        Item { id: holder; x: -clipper.x; y: -clipper.y; width: wipe.width; height: wipe.height }
    }
}
