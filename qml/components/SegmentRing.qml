// SegmentRing: Signal's playing ring (docs/ui/SIGNAL.md §1-2): `frac` of 60 arc segments lit in the
// accent, chapter `ticks` (fractions) in waveLight, and an outer notched ring in accentAlt that turns
// in 6° steps while `spinning`. Stepped, never smooth; still with reduced motion or when hidden.
import QtQuick
import Tympanicz

Item {
    id: ring
    property real frac: 0
    property var ticks: []
    property bool spinning: false
    property int segments: 60
    readonly property real r: Math.max(0, Math.min(width, height)) / 2
    readonly property real band: r * 0.16          // segment ring thickness
    readonly property int lit: Math.round(Math.max(0, Math.min(1, frac)) * segments)

    Canvas {
        id: inner
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const cx = width / 2, cy = height / 2, rr = ring.r * 0.8, n = ring.segments, gapA = 0.012
            ctx.lineWidth = ring.band
            for (let i = 0; i < n; ++i) {
                const a0 = i / n * Math.PI * 2 - Math.PI / 2 + gapA, a1 = (i + 1) / n * Math.PI * 2 - Math.PI / 2 - gapA
                ctx.strokeStyle = String(i < ring.lit ? Theme.accent : Theme.border)
                ctx.beginPath(); ctx.arc(cx, cy, rr, a0, a1, false); ctx.stroke()
            }
            ctx.strokeStyle = String(Theme.waveLight)
            ctx.lineWidth = Math.max(2, ring.r * 0.012)
            for (const t of ring.ticks) {
                const a = t * Math.PI * 2 - Math.PI / 2, r0 = rr - ring.band * 0.85, r1 = rr - ring.band * 0.6
                ctx.beginPath(); ctx.moveTo(cx + Math.cos(a) * r0, cy + Math.sin(a) * r0)
                ctx.lineTo(cx + Math.cos(a) * r1, cy + Math.sin(a) * r1); ctx.stroke()
            }
        }
        Connections { target: ring; function onLitChanged() { inner.requestPaint() } function onTicksChanged() { inner.requestPaint() } }
        Connections { target: Theme; function onChanged() { inner.requestPaint() } }
        onWidthChanged: requestPaint()
    }
    Canvas {
        id: outer
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const cx = width / 2, cy = height / 2, rr = ring.r * 0.97
            ctx.strokeStyle = String(Theme.accentAlt)
            ctx.lineWidth = ring.r * 0.045
            for (let i = 0; i < 12; ++i) {           // long, long, short notches around the circle
                const a0 = i / 12 * Math.PI * 2, len = (i % 3 ? 0.36 : 0.16)
                ctx.beginPath(); ctx.arc(cx, cy, rr, a0, a0 + len, false); ctx.stroke()
            }
        }
        Connections { target: Theme; function onChanged() { outer.requestPaint() } }
        onWidthChanged: requestPaint()
        Timer {
            interval: Motion.ms(180)
            repeat: true
            running: ring.spinning && ring.visible && !Motion.reduce
            onTriggered: outer.rotation = (outer.rotation + 6) % 360
        }
    }
}
