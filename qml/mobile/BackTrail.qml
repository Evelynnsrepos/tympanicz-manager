// BackTrail: the places gone through on the phone, so Back retraces them one by one down to the first.
// `here` is where the user is now: {page, view}, view being the page's own `place` (an open album, a settings
// section, ...) or null while that is still loading. Going back to the place before by hand also counts as Back.
import QtQuick

QtObject {
    id: trail
    property var here: null
    property var last: null
    property var past: []
    signal show(var place)   // bring this place back on screen; `here` must follow at once

    onHereChanged: Qt.callLater(note)   // one step may change several properties
    function same(a, b) { return JSON.stringify(a) === JSON.stringify(b) }
    function note() {
        const was = last
        last = here
        if (!was || !here || same(was, here) || (was.page === here.page && was.view === null))
            return
        if (past.length > 0 && same(past[past.length - 1], here))
            past = past.slice(0, -1)
        else
            past = past.concat([was]).slice(-100)
    }
    // False when this is the first place.
    function back() {
        note()
        if (past.length === 0)
            return false
        const place = past[past.length - 1]
        past = past.slice(0, -1)
        show(place)
        last = here
        return true
    }
}
