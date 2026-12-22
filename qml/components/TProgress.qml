// TProgress: a thin themed progress line, 0 to 1.
import QtQuick

Rectangle {
    id: bar
    property real value: 0
    implicitHeight: 6
    radius: Math.min(height / 2, Theme.radiusSmall)
    color: Theme.surfaceAlt
    Accessible.role: Accessible.ProgressBar
    Accessible.name: qsTr("%1 percent").arg(Math.round(value * 100))
    Rectangle {
        width: parent.width * Math.max(0, Math.min(1, bar.value))
        height: parent.height
        radius: parent.radius
        color: Theme.accent
    }
}
