// Decode: text that resolves out of block glyphs (Signal, docs/ui/SIGNAL.md §2). When `text`
// changes, every character starts as a random glyph and they settle left to right in `steps` hard
// steps. `replay()` runs it again on the current text (hover). Reduced motion: the text just changes.
import QtQuick
import Tympanicz

Text {
    id: dec
    property string target: ""
    property int steps: 8
    property int step: steps
    readonly property string glyphs: "█▓▒░▚▞■_/<>#01"
    text: step >= steps ? target : scrambled()

    function scrambled() {
        let out = ""
        for (let i = 0; i < target.length; ++i) {
            const c = target[i]
            out += c === " " || i / target.length < step / steps ? c : glyphs[Math.floor(Math.random() * glyphs.length)]
        }
        return out
    }
    function replay() {
        if (Motion.reduce || target.length === 0)
            return
        step = 0
        tick.restart()
    }
    onTargetChanged: replay()
    Timer {
        id: tick
        interval: Motion.ms(45)
        repeat: true
        onTriggered: { dec.step += 1; if (dec.step >= dec.steps) stop() }
    }
}
