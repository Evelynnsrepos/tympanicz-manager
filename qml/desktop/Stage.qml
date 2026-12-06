// Stage: the desktop page area as a place with stations (docs/UI-PLAN.md §4). At home it shows the
// pages and the player bar. Going to a station (south: Now playing, north: search, east: reader)
// slides the station in from its side while the page shrinks into a still snapshot card that
// parks in the corner away from it; clicking the card or Esc comes back. With reduced motion the
// camera is a short cross-fade. Ctrl+arrows move one step, Ctrl+F jumps north.
import QtQuick
import QtQuick.Effects
import Tympanicz

Item {
    id: stage
    default property alias home: homeArea.data
    property Component south: null
    property Component north: null
    property Component east: null
    property string station: ""        // "" (home), "south", "north" or "east"
    readonly property bool away: station !== ""
    clip: true

    function go(s) {
        if (s === station || (s !== "" && !stage[s]))
            return
        if (!away)
            snapshot.scheduleUpdate()   // the card shows the page as it was when we left
        station = s
    }
    function back() { go("") }
    // Ctrl+arrow: one step. From a station only the way back leads anywhere.
    function step(dir) {
        const opposite = { south: "up", north: "down", east: "left" }
        if (away) { if (opposite[station] === dir) back(); return }
        go({ down: "south", up: "north", right: "east" }[dir] || "")
    }

    Shortcut { sequence: "Esc"; enabled: stage.away; onActivated: stage.back() }
    Shortcut { sequence: "Ctrl+Down"; onActivated: stage.step("down") }
    Shortcut { sequence: "Ctrl+Up"; onActivated: stage.step("up") }
    Shortcut { sequence: "Ctrl+Right"; onActivated: stage.step("right") }
    Shortcut { sequence: "Ctrl+Left"; onActivated: stage.step("left") }

    Item {
        id: homeArea
        anchors.fill: parent
        // While away the snapshot hides the live page (hideSource), so a station costs no page renders.
        enabled: !stage.away
        opacity: stage.away && Motion.reduce ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Motion.durShort } }
    }

    component Station: Loader {
        id: st
        property string name
        property real offX: 0
        property real offY: 0
        readonly property bool here: stage.station === name
        width: stage.width
        height: stage.height
        x: here || Motion.reduce ? 0 : offX
        y: here || Motion.reduce ? 0 : offY
        opacity: here ? 1 : 0
        active: here || opacity > 0
        visible: active
        Behavior on x { enabled: !Motion.reduce; NumberAnimation { duration: Motion.durLong; easing.type: Motion.sweep } }
        Behavior on y { enabled: !Motion.reduce; NumberAnimation { duration: Motion.durLong; easing.type: Motion.sweep } }
        Behavior on opacity { NumberAnimation { duration: Motion.reduce ? Motion.durShort : Motion.durLong; easing.type: Motion.sweep } }
    }
    Station { name: "south"; sourceComponent: stage.south; offY: stage.height }
    Station { name: "north"; sourceComponent: stage.north; offY: -stage.height }
    Station { name: "east"; sourceComponent: stage.east; offX: stage.width }

    // The parked page: a still snapshot (live: false) in a rounded card, a fifth of the stage wide,
    // in the corner away from the station. Click it to go home.
    Rectangle {
        id: card
        readonly property real cw: stage.width / 5
        readonly property real ch: cw * stage.height / Math.max(1, stage.width)
        readonly property real m: Theme.spacing * 2
        readonly property bool moving: xAnim.running || yAnim.running || wAnim.running
        readonly property real parkX: stage.station === "east" ? m : stage.width - cw - m
        readonly property real parkY: stage.station === "north" ? stage.height - ch - m : m
        x: stage.away ? parkX : 0
        y: stage.away ? parkY : 0
        width: stage.away ? cw : stage.width
        height: stage.away ? ch : stage.height
        visible: (stage.away || moving) && !Motion.reduce
        z: 10
        radius: Theme.radiusLarge * (width / stage.width < 0.5 ? 1 : 0)
        color: Theme.background
        border.color: Theme.accent
        border.width: stage.away ? 1 : 0
        layer.enabled: Theme.glow > 0 && stage.away
        layer.effect: GlowEffect {}
        Behavior on x { NumberAnimation { id: xAnim; duration: Motion.durLong; easing.type: Motion.sweep } }
        Behavior on y { NumberAnimation { id: yAnim; duration: Motion.durLong; easing.type: Motion.sweep } }
        Behavior on width { NumberAnimation { id: wAnim; duration: Motion.durLong; easing.type: Motion.sweep } }
        Behavior on height { NumberAnimation { duration: Motion.durLong; easing.type: Motion.sweep } }

        ShaderEffectSource {
            id: snapshot
            anchors.fill: parent
            anchors.margins: card.border.width
            sourceItem: homeArea
            live: false
            hideSource: (stage.away || card.moving) && !Motion.reduce
            visible: false
        }
        // Rounded corners come from a mask (clip only cuts rectangles).
        Item {
            id: mask
            anchors.fill: snapshot
            visible: false
            layer.enabled: true
            Rectangle { anchors.fill: parent; radius: card.radius; color: "black" }
        }
        MultiEffect {
            anchors.fill: snapshot
            source: snapshot
            maskEnabled: true
            maskSource: mask
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler { enabled: stage.away; onTapped: stage.back() }
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Back to the page")
    }
}
