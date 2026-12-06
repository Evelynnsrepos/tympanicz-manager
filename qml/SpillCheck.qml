// SpillCheck: the edge check behind the flow walk (UiWalk.qml). scan(window) walks every visible
// item of the window and its overlay (open sheets, menus, dialogs) and reports each one that ends
// past the window's right edge or past a clipping parent's right edge: text or controls that spill
// off the screen. Sideways scrollers (a Flickable wider than it is, but not taller), rotated items
// and decorations that run off on purpose (ticker band, waves, grid, the big station title) are
// left out. popups(window) lists every Popup in the tree, so the walk can open each one in turn.
import QtQuick
import QtQuick.Controls
import Tympanicz

QtObject {
    id: check
    property var seen: ({})   // reported spills, so each shows once

    function onPurpose(p) {
        return p instanceof TickerBand || p instanceof WaveZone || p instanceof WaveBackdrop
            || p instanceof GridBackdrop || p instanceof StationTitle || p.rotation !== 0
            || (p instanceof ListView && p.orientation === ListView.Horizontal)
            || (p instanceof Flickable && (p.flickableDirection === Flickable.HorizontalFlick
                                           || (p.contentWidth > p.width + 1 && p.contentHeight <= p.height + 1)))
    }

    // Returns the number of new spills; each is logged as "ui-walk FAIL: spill ...".
    function scan(win, where) {
        let found = 0
        const W = win.width
        const visit = (it, edge) => {
            if (!it || !it.visible || it.opacity === 0 || onPurpose(it))
                return
            const r = it.mapToItem(null, 0, 0, it.width, it.height)
            // A plain Item draws nothing itself; its children are checked on their own.
            const plain = String(it).startsWith("QQuickItem(")
            if (!plain && r.y + r.height >= 0 && r.y <= win.height && it.width >= 2 && r.x < edge && r.x + r.width > edge + 1) {
                let label = String(it).split("(")[0] + (it.text !== undefined ? " '" + String(it.text).slice(0, 40) + "'" : "")
                for (let p = it.parent, n = 0; p && n < 4; p = p.parent, n++)
                    label += " < " + String(p).split("(")[0].replace(/_QML(TYPE)?_\d+/g, "")
                if (!check.seen[label]) {
                    check.seen[label] = true
                    found++
                    console.warn("ui-walk FAIL: spill on", where + ":", label, "ends at", Math.round(r.x + r.width), "past", Math.round(edge))
                }
            }
            const inner = it.clip ? Math.min(edge, r.x + r.width) : edge
            for (let i = 0; i < it.children.length; i++)
                visit(it.children[i], inner)
        }
        visit(win.contentItem, W)
        visit(win.overlay, W)
        return found
    }

    // Every Popup reachable through items' data lists (sheets, menus, dialogs), closed or open.
    function popups(win) {
        const out = []
        const visit = (o, depth) => {
            if (!o || depth > 200)
                return
            if (o instanceof Popup && out.indexOf(o) < 0)
                out.push(o)
            const kids = o.data !== undefined ? o.data : (o.contentItem ? [o.contentItem] : [])
            for (let i = 0; i < kids.length; i++)
                visit(kids[i], depth + 1)
            if (o instanceof Popup && o.contentItem)
                visit(o.contentItem, depth + 1)
        }
        visit(win.contentItem, 0)
        visit(win.overlay, 0)
        return out
    }
}
