// LineTabs: a horizontal, scrollable row of tall display-face labels. The current one is lit and
// marked by a glowing vertical accent line, the same mark the desktop taskbar uses.
// model: [[key, label], ...] or [[key, label, dot], ...] (dot: a small accent dot after the
// label, e.g. "playing"); emits activated(key).
import QtQuick
import Tympanicz

Flickable {
    id: tabs
    property var model: []
    property var current
    property int level: 2
    signal activated(var key)
    implicitHeight: row.implicitHeight
    implicitWidth: row.implicitWidth
    contentWidth: row.implicitWidth
    flickableDirection: Flickable.HorizontalFlick
    boundsBehavior: Flickable.StopAtBounds
    clip: true

    Row {
        id: row
        spacing: Theme.spacing * (tabs.level === 1 ? 2.5 : 1.8)
        Repeater {
            model: tabs.model
            Row {
                id: tab
                required property var modelData
                readonly property bool on: tabs.current === modelData[0]
                spacing: Theme.spacing * 0.8
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 3
                    height: label.implicitHeight * 0.72
                    radius: 1.5
                    color: Theme.accent
                    opacity: tab.on ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }
                    layer.enabled: Theme.glow > 0 && tab.on
                    layer.effect: GlowEffect {}
                }
                Heading {
                    id: label
                    level: tabs.level
                    text: tab.modelData[1]
                    color: tab.on ? Theme.text : hover.hovered ? Theme.textMuted : Qt.rgba(Theme.textMuted.r, Theme.textMuted.g, Theme.textMuted.b, 0.55)
                    Behavior on color { ColorAnimation { duration: Motion.durShort } }
                    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: tabs.activated(tab.modelData[0]) }
                }
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: tab.modelData.length > 2 && !!tab.modelData[2]
                    width: 7; height: 7; radius: 3.5
                    color: Theme.accent
                }
            }
        }
    }
}
