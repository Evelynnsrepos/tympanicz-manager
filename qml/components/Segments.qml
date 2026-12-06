// Segments: progress counted in blocks (Signal, docs/ui/SIGNAL.md §1): `frac` of the segments lit in
// the accent, the rest in the border colour. Segment width follows the height; drawn on a canvas so
// long bars stay cheap. Used by Seekbar (progress: "segments") and the card progress strip.
import QtQuick
import Tympanicz

Canvas {
    id: seg
    property real frac: 0
    property real segWidth: Math.max(3, height * 1.2)
    property real gap: Math.max(1, Math.round(height * 0.4))
    property color on: Theme.accent
    property color off: Theme.border
    readonly property int count: Math.max(1, Math.floor((width + gap) / (segWidth + gap)))
    readonly property int lit: Math.round(Math.max(0, Math.min(1, frac)) * count)
    renderStrategy: Canvas.Cooperative
    onLitChanged: requestPaint()
    onCountChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const w = (width - gap * (count - 1)) / count
        for (let i = 0; i < count; ++i) {
            ctx.fillStyle = String(i < lit ? on : off)
            ctx.fillRect(Math.round(i * (w + gap)), 0, Math.max(1, Math.round(w)), height)
        }
    }
    Connections { target: Theme; function onChanged() { seg.requestPaint() } }
}
