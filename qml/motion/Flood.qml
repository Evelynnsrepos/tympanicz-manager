// Flood: Signal's playback-start flash (docs/ui/SIGNAL.md §2): fills its parent with the accent for
// two frames when fire() is called. Only when the theme's effects.flood is on (which also needs the
// app's Flashes setting and no reduced motion), and at most once a second.
import QtQuick
import Tympanicz

Rectangle {
    id: flood
    property real last: 0
    anchors.fill: parent
    color: Theme.accent
    visible: false
    function fire() {
        const now = Date.now()
        if (!Theme.flood || now - last < 1000)
            return
        last = now
        visible = true
        off.restart()
    }
    Timer { id: off; interval: Motion.ms(50); onTriggered: flood.visible = false }
}
