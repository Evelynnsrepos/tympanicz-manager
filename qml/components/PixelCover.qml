// PixelCover: generated art for an item without a cover (Signal, effects.pixelCovers): a two-colour
// block field seeded by the title, the title's first letters huge and cropped at the bottom left,
// a catalogue code and a checker glyph. Same title, same picture, on every device.
import QtQuick
import Tympanicz

Canvas {
    id: pc
    property string title: ""
    renderStrategy: Canvas.Cooperative

    function hash(s) {
        let h = 2166136261
        for (let i = 0; i < s.length; ++i)
            h = Math.imul(h ^ s.charCodeAt(i), 16777619) >>> 0
        return h >>> 0
    }
    // Pairs of [ground, blocks]; the letters take whichever reads on the ground.
    readonly property var pairs: [[Theme.accentAlt, Theme.accent], [Theme.accent, Theme.accentAlt], [Theme.alert, "#000000"],
                                  [Theme.accentAlt, Theme.alert], ["#000000", Theme.accent], [Theme.waveLight, Theme.accentAlt]]
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const W = width, H = height, h = hash(title)
        let seed = h || 1
        const rnd = () => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return ((seed >>> 0) % 10000) / 10000 }
        const pair = pairs[h % pairs.length], dark = String(pair[0]) === "#000000"
        ctx.fillStyle = String(pair[0]); ctx.fillRect(0, 0, W, H)
        const n = 12, u = W / n
        ctx.fillStyle = String(pair[1])
        for (let i = 0; i < n; ++i)
            for (let j = 0; j < n; ++j) {
                const d = Math.sqrt(Math.pow(i - n * 0.7, 2) + Math.pow(j - n * 0.3, 2)) / n
                if (rnd() < 0.55 - d * 0.6)
                    ctx.fillRect(Math.floor(i * u), Math.floor(j * u), Math.ceil(u), Math.ceil(u))
            }
        const word = title.replace(/^(the|a|an|der|die|das) /i, "").split(" ")[0].toUpperCase().slice(0, 2)
        ctx.fillStyle = dark ? String(Theme.accent) : "#000000"
        ctx.font = "900 " + Math.round(W * 0.36) + "px \"" + Theme.displayFamily + "\""
        ctx.fillText(word, -W * 0.03, H * 1.02)
        ctx.font = "bold " + Math.max(7, Math.round(W * 0.05)) + "px \"" + Theme.monoFamily + "\""
        ctx.fillText("ABS-" + String(h % 9999).padStart(4, "0"), W * 0.06, H * 0.1)
        const c = W * 0.035
        for (let a = 0; a < 3; ++a)
            for (let b = 0; b < 3; ++b)
                if ((a + b) % 2 === 0)
                    ctx.fillRect(W * 0.82 + a * c, H * 0.05 + b * c, c, c)
    }
    onTitleChanged: requestPaint()
    onWidthChanged: requestPaint()
    Connections { target: Theme; function onChanged() { pc.requestPaint() } }
}
