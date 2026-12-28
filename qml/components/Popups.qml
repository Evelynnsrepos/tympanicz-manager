// Popups: which sheets, menus and dialogs a window has. all() finds every one through the items' data
// lists, top() the one Back closes, closeAll() clears the way to a page. The flow walk uses all() too.
pragma Singleton
import QtQuick
import QtQuick.Controls

QtObject {
    // Every Popup reachable through items' data lists, closed or open.
    function all(win) {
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
        visit(win.Overlay.overlay, 0)
        return out
    }
    function open(win) { return all(win).filter(p => p.visible && !(p instanceof ToolTip)) }

    // The one on top, or null. One that is just closing counts only when no other is open.
    function top(win) {
        const height = p => Array.prototype.indexOf.call(win.Overlay.overlay.children, p.contentItem.parent)
        return open(win).sort((a, b) => b.opened - a.opened || height(b) - height(a))[0] || null
    }
    function closeAll(win) { open(win).forEach(p => p.close()) }
}
