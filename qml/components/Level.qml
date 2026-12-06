// Level: a segmented meter for speed, sleep minutes and volume (docs/UI-PLAN.md §2, replaces the
// chip walls). Press or drag to pick, scroll or arrow keys to step. The last lit segment is in the
// accent. `lightFrom` draws the lit part above that value lighter (music ducked under speech).
// `ticks` are preset values marked under the meter; tapping a tick picks it.
import QtQuick
import Tympanicz

Item {
    id: level
    property real from: 0
    property real to: 1
    property real value: 0
    property real stepSize: 0.05
    property int segments: 20
    property real lightFrom: -1
    property var ticks: []                       // [value, ...] or [[value, label], ...]
    property var tickLabel: (v) => String(v)
    property string label: ""
    signal moved(real value)

    readonly property real span: Math.max(1e-9, to - from)
    readonly property real frac: Math.max(0, Math.min(1, (value - from) / span))
    readonly property int lit: Math.round(frac * segments)
    readonly property real gap: Math.max(2, Theme.spacing * 0.3)
    readonly property real segWidth: (width - gap * (segments - 1)) / segments
    readonly property real barHeight: Theme.spacing * 1.6

    implicitWidth: 260
    implicitHeight: Ui.touchMin + (ticks.length > 0 ? tickRow.height : 0)
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: label

    function clampStep(v) {
        v = Math.round((v - from) / stepSize) * stepSize + from
        return Math.max(from, Math.min(to, Number(v.toFixed(4))))
    }
    function pickAt(x) {
        const v = clampStep(from + Math.max(0, Math.min(1, x / width)) * span)
        if (Math.abs(v - value) > 1e-6)
            moved(v)
    }
    function step(n) {
        const v = clampStep(value + n * stepSize)
        if (Math.abs(v - value) > 1e-6)
            moved(v)
    }
    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)
    Keys.onDownPressed: step(-1)
    Keys.onUpPressed: step(1)

    Row {
        id: bar
        y: (Ui.touchMin - level.barHeight) / 2
        spacing: level.gap
        Repeater {
            model: level.segments
            Rectangle {
                required property int index
                readonly property bool on: index < level.lit
                readonly property bool last: index === level.lit - 1
                readonly property bool light: level.lightFrom >= 0
                                              && level.from + (index + 0.5) / level.segments * level.span > level.lightFrom
                width: level.segWidth
                height: level.barHeight
                radius: Theme.radiusSmall > 0 ? Math.min(width, height) / 3 : 0
                color: on ? Theme.accent : Theme.border
                opacity: !on ? 0.7 : last || (Ui.flood && !light) ? 1 : light ? 0.3 : 0.6
                Behavior on opacity { NumberAnimation { duration: Motion.durShort } }
                Behavior on color { ColorAnimation { duration: Motion.durShort } }
            }
        }
    }
    // Keyboard focus ring (law P2): an accent outline, only while focused.
    Rectangle {
        anchors.fill: bar
        anchors.margins: -level.gap
        visible: level.activeFocus
        color: "transparent"
        radius: Theme.radiusSmall / 2
        border.color: Theme.accent
        border.width: 2
    }

    MouseArea {
        width: parent.width
        height: Ui.touchMin
        preventStealing: true
        onPressed: (m) => { level.forceActiveFocus(); level.pickAt(m.x) }
        onPositionChanged: (m) => { if (pressed) level.pickAt(m.x) }
        onWheel: (w) => level.step(w.angleDelta.y > 0 || w.angleDelta.x > 0 ? 1 : -1)
    }

    Item {
        id: tickRow
        y: Ui.touchMin - Theme.spacing * 0.6
        width: parent.width
        height: Theme.fontSize * 1.4
        visible: level.ticks.length > 0
        Repeater {
            model: level.ticks
            Text {
                required property var modelData
                readonly property bool pair: typeof modelData === "object"   // [value, label]
                readonly property real v: pair ? modelData[0] : modelData
                readonly property bool here: Math.abs(level.value - v) < level.stepSize / 2
                x: Math.max(0, Math.min(level.width - width, (v - level.from) / level.span * level.width - width / 2))
                text: pair ? modelData[1] : level.tickLabel(v)
                color: here ? Theme.accent : Theme.textMuted
                font.pixelSize: Theme.fontSize * 0.8
                TapHandler { onTapped: level.moved(parent.v) }
            }
        }
    }
}
