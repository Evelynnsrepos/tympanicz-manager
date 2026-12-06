// BottomDock: the phone's primary navigation (docs/UI-PLAN.md §4, fixes P4): five icons with tall
// labels, Home, Library, Music, Search and More. The current one carries the accent line above it
// (the spine line, turned sideways). When the theme puts waves at the player, a thin wave band
// runs along the bottom edge, under the labels and never behind them (law V2).
import QtQuick
import Tympanicz

Item {
    id: dock
    property var entries: []          // [[key, label, icon], ...]
    property var current
    signal activated(var key)
    readonly property bool waves: Theme.waves && (Theme.waveZone === "player" || Theme.waveZone === "both")
    implicitHeight: Ui.touchMin + Theme.fontSize * 1.3 + Theme.spacing + (waves ? band.height : 0)

    WaveBackdrop {
        id: band
        visible: dock.waves
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: Theme.spacing * 1.8
        phase: 2.4
    }

    Row {
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: dock.waves ? band.top : parent.bottom }
        Repeater {
            model: dock.entries
            Item {
                id: slot
                required property var modelData
                readonly property bool on: dock.current === modelData[0]
                width: dock.width / dock.entries.length
                height: parent.height
                Accessible.role: Accessible.PageTab
                Accessible.name: modelData[1]
                Accessible.onPressAction: dock.activated(modelData[0])

                Rectangle {   // accent line above the current entry
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: slot.on ? 28 : 0
                    height: 3
                    radius: 1.5
                    color: Theme.accent
                    layer.enabled: Theme.glow > 0 && slot.on
                    layer.effect: GlowEffect {}
                    Behavior on width { NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }
                }
                Column {
                    anchors.centerIn: parent
                    spacing: 2
                    Icon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: slot.modelData[2]
                        size: 22
                        color: slot.on ? Theme.accent : Theme.textMuted
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: slot.modelData[1]
                        color: slot.on ? Theme.text : Theme.textMuted
                        font.family: Theme.fontFamily
                        font.weight: Font.Bold
                        font.capitalization: Font.AllUppercase
                        font.letterSpacing: 1.5
                        font.pixelSize: Theme.fontSize * 0.75
                    }
                }
                TapHandler { onTapped: dock.activated(slot.modelData[0]) }
            }
        }
    }
}
