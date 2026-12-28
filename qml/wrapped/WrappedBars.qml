// WrappedBars: listening per month as twelve bars, the largest one filled in.
import QtQuick
import Tympanicz

Row {
    id: bars
    required property var values          // 12 numbers
    required property color ink
    required property color soft
    required property real unit
    readonly property real most: Math.max(1, ...values)
    spacing: unit * 6
    Repeater {
        model: bars.values
        Column {
            id: bar
            required property real modelData
            required property int index
            width: (bars.width - bars.spacing * 11) / 12
            spacing: bars.unit * 5
            Item {
                width: parent.width
                height: bars.height - label.height - parent.spacing
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: Math.max(bars.unit * 3, parent.height * bar.modelData / bars.most)
                    radius: Theme.radiusSmall > 0 ? width / 3 : 0
                    color: bars.ink
                    opacity: bar.modelData === bars.most ? 1 : 0.4
                }
            }
            Text {
                id: label
                anchors.horizontalCenter: parent.horizontalCenter
                text: Qt.locale().standaloneMonthName(bar.index, Locale.NarrowFormat)
                color: bars.soft
                font.pixelSize: bars.unit * 12
            }
        }
    }
}
