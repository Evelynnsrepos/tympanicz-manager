// Brackets: four corner brackets that snap on around their parent on hover or focus (Signal,
// decor.brackets). Fill the target with negative margins; no animation, they cut on and off.
import QtQuick
import Tympanicz

Item {
    id: br
    property bool shown: false
    property real arm: 12
    property real thick: 2
    visible: shown && Theme.brackets
    Repeater {
        model: 4
        Item {
            required property int index
            readonly property bool atRight: index % 2 === 1
            readonly property bool atBottom: index > 1
            x: atRight ? br.width - br.arm : 0
            y: atBottom ? br.height - br.arm : 0
            width: br.arm
            height: br.arm
            Rectangle { width: br.arm; height: br.thick; y: parent.atBottom ? br.arm - br.thick : 0; color: Theme.accent }
            Rectangle { width: br.thick; height: br.arm; x: parent.atRight ? br.arm - br.thick : 0; color: Theme.accent }
        }
    }
}
