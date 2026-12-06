// WaveBackdrop: the wave zone (docs/UI-PLAN.md §2, law V2): layered organic ribbons in waveDeep,
// waveMid and waveLight drawn only inside this item's own rect, so they never run behind text.
// Placed as a band under the page header and behind the player bar or phone dock. Static (M5).
import QtQuick

Canvas {
    id: canvas
    property real phase: 0        // shifts the ribbons so two zones on one screen don't match
    renderStrategy: Canvas.Cooperative

    function waveY(x, w, base, amp, ph) {
        return base + amp * Math.sin(x / w * Math.PI * 2.2 + ph) + amp * 0.4 * Math.sin(x / w * Math.PI * 5 + ph * 2)
    }
    // One ribbon: a thick wavy stroke centred on `base` (fraction of the height).
    function ribbon(ctx, w, h, base, color, ph, thickness) {
        const amp = h * 0.16
        ctx.strokeStyle = String(color)
        ctx.lineWidth = thickness
        ctx.lineCap = "round"
        ctx.beginPath()
        for (let x = 0; x <= w + 8; x += 8) {
            const y = waveY(x, w, h * base, amp, ph)
            x === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y)
        }
        ctx.stroke()
    }

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const w = width, h = height, t = h * 0.26
        ribbon(ctx, w, h, 0.38, Theme.waveDeep, phase, t)
        ribbon(ctx, w, h, 0.5, Theme.waveMid, phase + 0.5, t * 0.8)
        ribbon(ctx, w, h, 0.62, Theme.waveLight, phase + 0.9, t * 0.45)
    }
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections { target: Theme; function onChanged() { canvas.requestPaint() } }
}
