// Roll: a readout whose digits roll like a counter when they change (sleep countdown, clock,
// speed). Uses the Readout type role: the body face with tabular figures. Reduced motion: no roll.
import QtQuick
import Tympanicz

Row {
    id: roll
    property string text: ""
    property color color: Theme.text
    property real pixelSize: Theme.fontSize
    property string family: Theme.fontFamily
    property bool bold: false
    readonly property real lineHeight: probe.implicitHeight

    Text { id: probe; visible: false; text: "0"; font: digitFont }
    readonly property font digitFont: Qt.font({ family: roll.family, pixelSize: roll.pixelSize,
                                                bold: roll.bold, features: { "tnum": 1 } })

    Repeater {
        model: roll.text.length
        Item {
            id: cell
            required property int index
            readonly property string ch: roll.text.charAt(index)
            readonly property bool digit: ch >= "0" && ch <= "9"
            width: digit ? digitWidth.implicitWidth : glyph.implicitWidth
            height: roll.lineHeight
            clip: digit

            Text { id: digitWidth; visible: false; text: "0"; font: roll.digitFont }
            Text { id: glyph; visible: !cell.digit; text: cell.ch; color: roll.color; font: roll.digitFont }
            Column {
                visible: cell.digit
                y: cell.digit ? -Number(cell.ch) * roll.lineHeight : 0
                Behavior on y {
                    enabled: !Motion.reduce
                    NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease }
                }
                Repeater {
                    model: 10
                    Text {
                        required property int index
                        height: roll.lineHeight
                        text: index
                        color: roll.color
                        font: roll.digitFont
                    }
                }
            }
        }
    }
}
