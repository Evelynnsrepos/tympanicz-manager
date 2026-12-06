// GridBackdrop: Signal's ground texture (docs/ui/SIGNAL.md §1): a faint dot grid every 16 px in the
// border colour and crosshair marks at the four corners. Static; drawn once per size or theme change.
import QtQuick
import Tympanicz

Canvas {
    id: grid
    property real step: 16
    renderStrategy: Canvas.Cooperative
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.fillStyle = String(Theme.border)
        for (let y = step; y < height; y += step)
            for (let x = step; x < width; x += step)
                ctx.fillRect(x - 1, y - 1, 2, 2)
        ctx.strokeStyle = String(Theme.textMuted)
        ctx.globalAlpha = 0.5
        ctx.lineWidth = 1
        const m = step * 1.5, a = 6
        for (const [x, y] of [[m, m], [width - m, m], [m, height - m], [width - m, height - m]]) {
            ctx.beginPath()
            ctx.moveTo(x - a, y); ctx.lineTo(x + a, y)
            ctx.moveTo(x, y - a); ctx.lineTo(x, y + a)
            ctx.stroke()
        }
    }
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections { target: Theme; function onChanged() { grid.requestPaint() } }
}
