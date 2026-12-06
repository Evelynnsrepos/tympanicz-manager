// BlockWipe: Signal's reveal (docs/ui/SIGNAL.md §2): a 12 × 8 grid of accent blocks over the
// content. `cover` goes 0..1: at 0 no block shows, at 1 all do; blocks switch in a fixed shuffled
// order, so a stepped animation of `cover` fills and clears the grid at random. Used by Wipe.
import QtQuick
import Tympanicz

Grid {
    id: bw
    property real cover: 0
    property color color: Theme.accent
    columns: 12
    rows: 8
    readonly property int count: columns * rows
    // Shuffled rank of each block (a fixed permutation: i * 37 mod 96 visits every cell once).
    function rank(i) { return (i * 37) % count }
    Repeater {
        model: bw.count
        Rectangle {
            required property int index
            width: bw.width / bw.columns
            height: bw.height / bw.rows
            color: bw.color
            visible: bw.rank(index) < Math.round(bw.cover * bw.count)
        }
    }
}
