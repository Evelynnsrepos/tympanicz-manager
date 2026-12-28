// WrappedTotals: label and value lines on a wrapped card, with a hairline between them.
import QtQuick
import Tympanicz

Column {
    id: totals
    required property var rows            // [[label, value], ...]
    required property color ink
    required property color soft
    required property real unit
    Repeater {
        model: totals.rows
        Item {
            id: row
            required property var modelData
            width: totals.width
            height: totals.unit * 52
            Rectangle { width: parent.width; height: totals.unit; color: totals.soft; opacity: 0.4 }
            Column {
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                Text { text: row.modelData[0]; color: totals.soft; font { family: Theme.monoFamily; pixelSize: totals.unit * 11 } }
                Text { width: parent.width; text: row.modelData[1]; color: totals.ink; font { pixelSize: totals.unit * 18; weight: Font.DemiBold } elide: Text.ElideRight }
            }
        }
    }
}
