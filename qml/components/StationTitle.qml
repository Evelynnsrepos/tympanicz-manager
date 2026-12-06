// StationTitle: a station's name as a huge outlined title cropped by the bottom edge, drawn below
// the content's contrast (Station type role, UI-PLAN §7; law V2). Put it first in a clipping
// parent so everything else draws over it. Off when the theme's decor.stationTitles is off.
import QtQuick
import Tympanicz

Text {
    property real sizeFactor: 1   // 0.6 on phones
    visible: Theme.stationTitles
    anchors { left: parent.left; bottom: parent.bottom; bottomMargin: -font.pixelSize * 0.28 }
    color: "transparent"
    style: Text.Outline
    styleColor: Theme.text
    opacity: 0.06
    font.family: Theme.displayFamily
    font.capitalization: Font.AllUppercase
    font.pixelSize: Theme.fontSize * 9 * sizeFactor
    lineHeight: 0.8
    elide: Text.ElideNone
}
