// SlimTaskbar: navigation for medium windows (tablets, narrow desktop windows; UI-PLAN §4): a
// 56 px bar of icons with tooltips and the accent line on the current entry, Settings and the
// account at the bottom. Same destinations as the phone dock and More sheet.
import QtQuick
import QtQuick.Controls
import Tympanicz

Rectangle {
    id: bar
    property var entries: []          // [[key, label, icon], ...]
    property var bottomEntries: []
    property var current
    signal activated(var key)
    implicitWidth: 56
    radius: Theme.radiusLarge
    color: Theme.surface

    component Entry: IconButton {
        id: entry
        required property var modelData
        readonly property bool on: bar.current === modelData[0]
        anchors.horizontalCenter: parent.horizontalCenter
        iconName: modelData[2]
        tip: modelData[1]
        active: on
        Accessible.name: modelData[1]
        onClicked: bar.activated(modelData[0])
        Rectangle {
            x: -(bar.width - entry.width) / 2 + 3
            anchors.verticalCenter: parent.verticalCenter
            width: 3
            height: entry.on ? entry.height * 0.7 : 0
            radius: 1.5
            color: Theme.accent
            Behavior on height { NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }
        }
    }

    Column {
        anchors { top: parent.top; left: parent.left; right: parent.right; topMargin: Theme.spacing * 1.5 }
        // A few entries spread over the whole height, so each is easy to hit.
        spacing: bar.bottomEntries.length ? Theme.spacing * 0.6 : (bar.height - Theme.spacing * 3 - bar.entries.length * 38) / Math.max(1, bar.entries.length - 1)
        Repeater { model: bar.entries; Entry {} }
    }
    Column {
        anchors { bottom: parent.bottom; left: parent.left; right: parent.right; bottomMargin: Theme.spacing * 1.5 }
        spacing: Theme.spacing * 0.6
        Repeater { model: bar.bottomEntries; Entry {} }
    }
}
