// SpillCheck: the edge check behind the flow walk (UiWalk.qml). scan(window) walks every visible
// item of the window and its overlay (open sheets, menus, dialogs) and reports each one that ends
// past the window's right edge or past a clipping parent's right edge: text or controls that spill
// off the screen. Also text wider than the box it stands in, and a StateView that shows while its list has
// content. Sideways scrollers (a Flickable wider than it is, but not taller), rotated items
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

    // Returns the number of new spills; each is logged as "ui-walk FAIL: spill ...".
    function scan(win, where) {
        let found = 0
        const W = win.width
        const report = (it, what) => {
            let label = String(it).split("(")[0] + (it.text !== undefined ? " '" + String(it.text).slice(0, 40) + "'" : "")
            for (let p = it.parent, n = 0; p && n < 4; p = p.parent, n++)
                label += " < " + String(p).split("(")[0].replace(/_QML(TYPE)?_\d+/g, "")
            if (check.seen[label]) return
            check.seen[label] = true
            found++
            console.warn("ui-walk FAIL: spill on", where + ":", label, what)
        }
        // `card`: left and right edge of the box the item is in, for text that runs out of it.
        const visit = (it, edge, card) => {
            if (!it || !it.visible || it.opacity === 0 || onPurpose(it))
                return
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
            const box = it instanceof Rectangle && it.width >= Ui.touchMin && it.children.length > 0 ? [r.x, r.x + r.width] : card
            const inner = it.clip ? Math.min(edge, r.x + r.width) : edge
            for (let i = 0; i < it.children.length; i++)
                visit(it.children[i], inner, box)
        }
        visit(win.contentItem, W, [0, W])
        visit(win.Overlay.overlay, W, [0, W])
        return found
    }
}
