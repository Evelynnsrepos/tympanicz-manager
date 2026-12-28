// WrappedArt: the ground of a wrapped card, drawn in the theme's own shapes: a field of blocks in square themes
// (Signal), rings around a corner in round ones. Seeded, so a card always looks the same.
import QtQuick
import Tympanicz

Canvas {
    id: art
    property color ink: Theme.accent
    property int seed: 1
    property bool fromRight: seed % 2 === 0   // the corner it starts from
    renderStrategy: Canvas.Cooperative
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const W = width, H = height
        let s = seed * 2654435761 >>> 0 || 1
        const rnd = () => { s ^= s << 13; s ^= s >>> 17; s ^= s << 5; return ((s >>> 0) % 10000) / 10000 }
        ctx.fillStyle = ctx.strokeStyle = String(ink)
        if (Theme.radiusSmall > 0) {
            const cx = fromRight ? W : 0
            ctx.lineWidth = W * 0.035
            for (let i = 1; i < 9 && W * (0.115 * i + 0.02) < H; ++i) {   // no ring is cut off at the bottom
                ctx.globalAlpha = 0.5 - i * 0.05
                ctx.beginPath(); ctx.arc(cx, 0, W * 0.115 * i, 0, Math.PI * 2); ctx.stroke()
            }
            return
        }
        // Dense in the top corner, gone where the text begins.
        const n = 12, u = W / n
        for (let y = 0; (y + 1) * u <= H + 1; ++y)
            for (let x = 0; x < n; ++x) {
                const d = Math.hypot((fromRight ? n - 1 - x : x), y * 1.25) / n
                if (rnd() < 0.8 - d * 1.15)
                    ctx.fillRect(Math.floor(x * u), Math.floor(y * u), Math.ceil(u), Math.ceil(u))
            }
    }
    onInkChanged: requestPaint()
    onSeedChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections { target: Theme; function onChanged() { art.requestPaint() } }
}
