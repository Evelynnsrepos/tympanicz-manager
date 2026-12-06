// Seekbar: themed slider used for playback position, speed and volume.
// With wavy: true (a playback bar) the played part follows the theme's effects.progress: a wave,
// counted segments (Signal) or a plain line.
import QtQuick
import QtQuick.Controls

Slider {
    id: control
    property bool wavy: false
    readonly property bool drawWave: wavy && Theme.progressStyle === "wave"
    readonly property bool drawSegments: wavy && Theme.progressStyle === "segments"
    implicitHeight: drawWave ? 32 : 24
    background: Item {
        x: control.leftPadding
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.availableWidth
        height: control.drawWave ? 16 : control.drawSegments ? 8 : 4
        Segments {
            visible: control.drawSegments
            anchors.fill: parent
            frac: control.visualPosition
        }
        Rectangle {   // remaining (and the whole track when flat)
            visible: !control.drawSegments
            anchors.verticalCenter: parent.verticalCenter
            x: control.drawWave ? control.visualPosition * parent.width : 0
            width: parent.width - x
            height: 4
            radius: 2
            color: Theme.border
        }
        Rectangle {
            visible: !control.drawWave && !control.drawSegments
            anchors.verticalCenter: parent.verticalCenter
            width: control.visualPosition * parent.width
            height: 4
            radius: 2
            color: Theme.accent
        }
        Canvas {
            id: wave
            visible: control.drawWave
            anchors.fill: parent
            layer.enabled: Theme.glow > 0
            layer.effect: GlowEffect {}
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                const end = control.visualPosition * width, mid = height / 2
                ctx.strokeStyle = String(Theme.accent)
                ctx.lineWidth = 4
                ctx.lineCap = "round"
                ctx.beginPath()
                for (let x = 2; x <= end; x += 2)
                    x === 2 ? ctx.moveTo(x, mid) : ctx.lineTo(x, mid + Math.sin(x / 7) * (mid - 3))
                ctx.stroke()
            }
            Connections { target: control; function onVisualPositionChanged() { wave.requestPaint() } }
            Connections { target: Theme; function onChanged() { wave.requestPaint() } }
            onWidthChanged: requestPaint()
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + control.availableHeight / 2 - height / 2
        width: control.drawSegments ? (control.pressed || control.hovered ? 6 : 4) : control.pressed || control.hovered ? 14 : 10
        height: control.drawWave ? 20 : control.drawSegments ? 20 : width
        radius: Ui.pill(width)
        color: control.drawSegments ? Theme.text : Theme.accent
    }
}
