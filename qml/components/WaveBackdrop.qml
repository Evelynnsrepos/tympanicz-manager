// WaveBackdrop: layered organic wave ribbons (waveDeep, waveMid, waveLight) across the top
// and bottom of the window, from the design language. Shown when the theme enables "waves".
import QtQuick

Canvas {
    id: canvas
    // Ribbon edges as fractions of height; each band is drawn back to front.
    property real topEdge: 0.24
    property real bottomEdge: 0.76
    renderStrategy: Canvas.Cooperative

    function waveY(x, w, base, amp, phase) {
        return base + amp * Math.sin(x / w * Math.PI * 2.2 + phase) + amp * 0.4 * Math.sin(x / w * Math.PI * 5 + phase * 2)
    }
    // Fills from the window edge (top or bottom) to a wavy line.
    function fillTo(ctx, w, h, base, amp, phase, color, fromTop) {
        ctx.fillStyle = String(color)
        ctx.beginPath()
        ctx.moveTo(0, fromTop ? 0 : h)
        for (let x = 0; x <= w + 8; x += 8)
            ctx.lineTo(x, waveY(x, w, base, amp, phase))
        ctx.lineTo(w, fromTop ? 0 : h)
        ctx.closePath()
        ctx.fill()
    }
    function band(ctx, w, h, edge, fromTop) {
        const dir = fromTop ? -1 : 1   // ribbons step toward the window edge
        const step = h * 0.025, amp = h * 0.03
        fillTo(ctx, w, h, h * edge, amp, 0.0, Theme.waveDeep, fromTop)
        fillTo(ctx, w, h, h * edge + dir * step, amp, 0.5, Theme.waveMid, fromTop)
        fillTo(ctx, w, h, h * edge + dir * step * 2, amp, 0.9, Theme.waveLight, fromTop)
        fillTo(ctx, w, h, h * edge + dir * step * 3, amp, 1.2, Theme.background, fromTop)
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        band(ctx, width, height, topEdge, true)
        band(ctx, width, height, bottomEdge, false)
    }
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections { target: Theme; function onChanged() { canvas.requestPaint() } }
}
