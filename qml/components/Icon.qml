// Icon: a Lucide line icon from icons.js, drawn with Shapes in any color. Drawn a little narrower
// than tall (stretch) to sit with the condensed type, and always centered in its box.
import QtQuick
import QtQuick.Shapes
import "icons.js" as Icons

Item {
    id: icon
    property string name
    property color color: Theme.text
    property real size: 20
    property real stretch: 0.84   // width / height
    property bool filled: false   // solid glyph (the big play / pause)
    implicitWidth: size
    implicitHeight: size

    Shape {
        anchors.centerIn: parent
        width: icon.size * icon.stretch
        height: icon.size
        layer.enabled: true   // multisampled: Shapes are not antialiased otherwise
        layer.samples: 8
        ShapePath {
            scale: Qt.size(icon.size * icon.stretch / 24, icon.size / 24)
            strokeColor: icon.color
            strokeWidth: Math.max(1.25, icon.size / 12)
            fillColor: icon.filled ? icon.color : "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: Icons.paths[icon.name] || "" }
        }
    }
}
