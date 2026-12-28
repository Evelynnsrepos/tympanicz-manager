// SpillCheck: the edge check behind the flow walk (UiWalk.qml). scan(window) walks every visible
// item of the window and its overlay (open sheets, menus, dialogs) and reports each one that ends
// past the window's right edge or past a clipping parent's right edge: text or controls that spill
// off the screen. Also text wider than the box it stands in, and a StateView that shows while its list has
// content; anything cut off at the bottom where nothing scrolls to it; and texts or buttons that lie over each
// other in the same layer (page, sheet). Sideways scrollers (a Flickable wider than it is, but not taller), rotated items
// and decorations that run off on purpose (ticker band, waves, grid, the big station title) are
// left out.
import QtQuick
import QtQuick.Controls
import Tympanicz

QtObject {
    id: check
    property var seen: ({})   // reported spills, so each shows once

    function onPurpose(p) {
        return p instanceof TickerBand || p instanceof WaveZone || p instanceof WaveBackdrop
            || p instanceof GlowEffect || p instanceof ShaderEffectSource   // the slices of a page change, on their way
            || p instanceof GridBackdrop || p instanceof StationTitle || p.rotation !== 0
            || (p instanceof ListView && p.orientation === ListView.Horizontal)
            || (p instanceof Flickable && (p.flickableDirection === Flickable.HorizontalFlick
                                           || (p.contentWidth > p.width + 1 && p.contentHeight <= p.height + 1)))
    }

    property var before: []   // what the last look found
    // Looks, and returns whether to look again: only what is there twice, in the same place, is a fault. The rest is
    // on its way (a sheet that closes, a page that slides in). Each is logged once as "ui-walk FAIL: spill ...".
    function scan(win, where) {
        const found = look(win)
        const still = found.filter(f => before.includes(f))
        still.forEach(f => { seen[f.split(" | ")[0]] = true; console.warn("ui-walk FAIL: spill on", where + ":", f) })
        const again = found.length > 0 && before.length === 0
        before = again ? found : []
        return again
    }
    function look(win) {
        const found = []
        const W = win.width
        const report = (it, what) => {
            let label = String(it).split("(")[0] + (it.text !== undefined ? " '" + String(it.text).slice(0, 40) + "'" : "")
            for (let p = it.parent, n = 0; p && n < 4; p = p.parent, n++)
                label += " < " + String(p).split("(")[0].replace(/_QML(TYPE)?_\d+/g, "")
            if (check.seen[label]) return
            found.push(label + " | " + what)
        }
        // `card`: left and right edge of the box the item is in, for text that runs out of it.
        const stations = []
        let top = null
        // `floor`: the lowest line that can be seen or scrolled to. `seen`: the part of the window that shows the item.
        // `marks`: the texts and buttons met, for the look at what lies over what.
        const visit = (it, edge, card, floor, seen, marks) => {
            if (!it || !it.visible || it.opacity === 0 || onPurpose(it))
                return
            if (/^Station(_QML|\()/.test(String(it)) && it !== top) { stations.push(it); return }   // lies over the page: a layer of its own
            if (it instanceof StateView && it.mode === "")
                report(it, "shows although it has nothing to say")
            const r = it.mapToItem(null, 0, 0, it.width, it.height)
            // A plain Item draws nothing itself; its children are checked on their own.
            const plain = String(it).startsWith("QQuickItem(")
            if (!plain && r.y + r.height >= 0 && r.y <= win.height && it.width >= 2 && r.x < edge && r.x + r.width > edge + 1)
                report(it, "ends at " + Math.round(r.x + r.width) + " past " + Math.round(edge))
            const wide = it instanceof Text && it.width > 0 ? it.contentWidth * r.width / it.width : 0   // on screen: a card can be scaled
            if (wide > 0 && (r.x < card[0] - 1 || r.x + wide > card[1] + 1))
                report(it, "is " + Math.round(wide) + " wide in a box of " + Math.round(card[1] - card[0]))
            const mark = it instanceof Text ? it.text.length > 0 : it instanceof AbstractButton
            if (mark && it.width >= 2) {
                const h = it instanceof Text ? Math.min(it.contentHeight, it.height) * r.height / Math.max(1, it.height) : r.height
                if (r.y < floor && r.y + h > floor + Math.max(3, it instanceof Text ? h * 0.2 : 0))
                    report(it, "is cut off at the bottom: ends at " + Math.round(r.y + h) + " past " + Math.round(floor))
                const w = wide > 0 ? wide : r.width
                const dx = !(it instanceof Text) || it.horizontalAlignment === Text.AlignLeft ? 0 : it.horizontalAlignment === Text.AlignHCenter ? (r.width - w) / 2 : r.width - w
                const m = { it: it, l: Math.max(r.x + dx, seen[0]), t: Math.max(r.y, seen[1]), r: Math.min(r.x + dx + w, seen[2]), b: Math.min(r.y + h, seen[3]) }
                if (m.r - m.l > 4 && m.b - m.t > 4) marks.push(m)
            }
            const box = it instanceof Rectangle && it.width >= Ui.touchMin && it.children.length > 0 ? [r.x, r.x + r.width] : card
            const inner = it.clip ? Math.min(edge, r.x + r.width) : edge
            const scrolls = it instanceof Flickable && it.contentHeight + it.topMargin + it.bottomMargin > it.height + 1 && it.interactive
            const low = scrolls ? Infinity : it.clip ? Math.min(floor, r.y + r.height) : floor
            const view = it.clip ? [Math.max(seen[0], r.x), Math.max(seen[1], r.y), Math.min(seen[2], r.x + r.width), Math.min(seen[3], r.y + r.height)] : seen
            for (let i = 0; i < it.children.length; i++)
                visit(it.children[i], inner, box, low, view, marks)
        }
        const inside = (it, other) => { for (let p = it.parent; p; p = p.parent) if (p === other) return true; return false }
        const layer = (it) => {
            top = it
            const marks = []
            visit(it, W, [0, W], win.height, [0, 0, W, win.height], marks)
            for (let i = 0; i < marks.length; i++)
                for (let j = i + 1; j < marks.length; j++) {
                    const a = marks[i], b = marks[j]
                    if (Math.min(a.r, b.r) - Math.max(a.l, b.l) > 4 && Math.min(a.b, b.b) - Math.max(a.t, b.t) > 4 && !inside(a.it, b.it) && !inside(b.it, a.it))
                        report(b.it, "lies over " + String(a.it).split("(")[0] + (a.it.text !== undefined ? " '" + String(a.it.text).slice(0, 40) + "'" : ""))
                }
        }
        layer(win.contentItem)
        while (stations.length) layer(stations.pop())
        const sheets = win.Overlay.overlay.children
        for (let i = 0; i < sheets.length; i++) layer(sheets[i])
        return found
    }
}
