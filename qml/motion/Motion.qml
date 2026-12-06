// Motion: the app's motion vocabulary (docs/UI-PLAN.md §8, laws M1–M5). Three durations scaled by
// the theme's motion.scale through Theme.ms(), three curves, and the reduced-motion switch.
// motion.style "signal" (docs/ui/SIGNAL.md §2) swaps the curves for snappy expo ones and makes the
// primitives cut: Swap decodes, Wipe uses blocks, page changes slice-cut.
pragma Singleton
import QtQuick

QtObject {
    readonly property bool reduce: Theme.reduceMotion
    readonly property bool signal: Theme.motionStyle === "signal"
    readonly property int durShort: Theme.ms(Theme.motionShort)
    readonly property int durMedium: Theme.ms(Theme.motionMedium)
    readonly property int durLong: Theme.ms(Theme.motionLong)
    // x-shell's three curves, never overshooting: standard, accelerate out, slow-fast-slow.
    readonly property int ease: signal ? Easing.OutExpo : Easing.OutCubic
    readonly property int easeIn: signal ? Easing.InExpo : Easing.InCubic
    readonly property int sweep: signal ? Easing.InOutExpo : Easing.InOutCubic
    // For the odd fixed length (the disc's turn): still scaled by motion.scale.
    function ms(v) { return Theme.ms(v) }
}
