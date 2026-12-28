// Ui: window class and grid maths shared by every page (docs/UI-PLAN.md §3, law P4). Main.qml feeds
// it the window width and platform; pages read windowClass instead of measuring widths themselves.
pragma Singleton
import QtQuick

QtObject {
    property real windowWidth: 1200
    property real windowHeight: 780
    // What the status bar, the navigation bar and the camera cover. The window keeps its pages clear of it (Qt); a
    // sheet fills the whole window, so it adds this to its padding.
    property var safe: ({ left: 0, top: 0, right: 0, bottom: 0 })
    property bool phone: false        // Android / iOS, or --mobile
    // compact < 600 ≤ medium < 1024 ≤ expanded < 1600 ≤ wide
    readonly property string windowClass: windowWidth < 600 ? "compact" : windowWidth < 1024 ? "medium"
                                          : phone ? "medium" : windowWidth < 1600 ? "expanded" : "wide"
    readonly property bool mobileShell: windowClass === "compact" || windowClass === "medium"
    // A phone held sideways: wide enough for the medium layout, but with little height. Headers, the mini player
    // and sheets take less of it, and what stands below each other elsewhere stands side by side.
    readonly property bool low: windowClass === "medium" && windowHeight < 500
    // Phones: small enough for the design's 3-column grid from 360 px wide up.
    readonly property real tileMin: windowClass === "compact" ? 100 : low ? 120 : 180
    readonly property real gutter: Theme.spacing
    readonly property real margin: Theme.spacing * (windowClass === "compact" ? 1.5 : 2)
    readonly property real touchMin: 44
    // Signal look (docs/ui/SIGNAL.md): wide expanded type, and active items as solid accent floods.
    readonly property bool wide: Theme.typePreset === "wide"
    readonly property bool flood: Theme.motionStyle === "signal"
    // Round ends for pills and dots, unless the theme is square (radiusSmall 0, as in Signal).
    function pill(size) { return Theme.radiusSmall > 0 ? size / 2 : 0 }

    // Columns for a cover grid of `width`: floor((width + gutter) / (tileMin + gutter)), at least 1.
    function columns(width) { return Math.max(1, Math.floor((width + gutter) / (tileMin + gutter))) }
    function cellWidth(width) { return Math.floor(width / columns(width)) }
}
