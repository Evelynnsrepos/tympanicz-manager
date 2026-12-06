// TickerBand: Signal's wave zone (docs/ui/SIGNAL.md §1): a strip in accentAlt (alert when `alert`)
// with `text` running across it in heavy caps, or, when there is no text or the band is too thin
// to read, a stream of data blocks. Never behind other text (law V2). Stops when hidden or with
// reduced motion.
import QtQuick
import Tympanicz

Rectangle {
    id: band
    property string text: ""
    property bool alert: false
    property real phase: 0                 // offsets the block pattern so two bands differ
    readonly property bool words: text.length > 0 && height >= 18
    readonly property bool running: visible && !Motion.reduce
    color: alert ? Theme.alert : Theme.accentAlt
    clip: true

    // One run of the content; two copies side by side scroll left by one run width, then wrap.
    Row {
        id: strip
        y: 0
        height: band.height
        Repeater {
            model: 2
            Item {
                width: band.words ? runText.implicitWidth : blocks.width
                height: band.height
                Text {
                    id: runText
                    visible: band.words
                    anchors.verticalCenter: parent.verticalCenter
                    text: (band.text.replace(/ /g, "_") + "_").repeat(Math.max(2, Math.ceil(band.width / Math.max(1, band.text.length * band.height * 0.5))))
                    color: Theme.accentText
                    font.family: Theme.displayFamily
                    font.weight: Font.Black
                    font.capitalization: Font.AllUppercase
                    font.pixelSize: band.height * 0.5
                }
                Row {
                    id: blocks
                    visible: !band.words
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: band.height * 0.5
                    Repeater {
                        model: Math.ceil(band.width / Math.max(4, band.height * 1.5)) + 1
                        Rectangle {
                            required property int index
                            // Deterministic widths: 1..4 blocks, a few gaps, like a data stream.
                            readonly property int n: (index * 7 + Math.round(band.phase * 3)) % 5
                            width: band.height * (n === 0 ? 0.01 : n) * 0.5
                            height: band.height * 0.5
                            color: Theme.accentText
                            opacity: n === 0 ? 0 : 1
                        }
                    }
                }
            }
        }
        NumberAnimation on x {
            running: band.running
            from: 0; to: -strip.width / 2
            duration: Motion.ms(Math.max(4000, strip.width / 2 * 18))
            loops: Animation.Infinite
        }
    }
}
