// Grow: its content stretches out from one end (`from`: left, right, top, bottom) when shown and
// shrinks back when hidden. Used for the accent line, taskbar peeks and meters. Reduced motion: a fade.
import QtQuick
import Tympanicz

Item {
    id: grow
    property bool shown: true
    property string from: "left"
    property int duration: Motion.durShort
    default property alias content: box.data
    readonly property bool horizontal: from === "left" || from === "right"

    property real progress: shown ? 1 : 0
    Behavior on progress {
        enabled: !Motion.reduce
        NumberAnimation { duration: grow.duration; easing.type: grow.shown ? Motion.ease : Motion.easeIn }
    }
    opacity: Motion.reduce ? (shown ? 1 : 0) : 1
    Behavior on opacity { enabled: Motion.reduce; NumberAnimation { duration: Motion.durShort } }
    visible: Motion.reduce ? opacity > 0 : progress > 0

    Item {
        id: box
        anchors.fill: parent
        readonly property real f: Motion.reduce ? 1 : grow.progress
        transform: Scale {
            origin.x: grow.from === "right" ? grow.width : 0
            origin.y: grow.from === "bottom" ? grow.height : 0
            xScale: grow.horizontal ? box.f : 1
            yScale: grow.horizontal ? 1 : box.f
        }
    }
}
