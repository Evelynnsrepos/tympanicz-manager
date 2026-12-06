// Motion: the app's motion vocabulary (docs/UI-PLAN.md §8, laws M1–M5). Three durations scaled by
// the theme's motion.scale through Theme.ms(), three curves, and the reduced-motion switch.
pragma Singleton
import QtQuick

QtObject {
    readonly property bool reduce: Theme.reduceMotion
    readonly property int durShort: Theme.ms(Theme.motionShort)
    readonly property int durMedium: Theme.ms(Theme.motionMedium)
    readonly property int durLong: Theme.ms(Theme.motionLong)
    // x-shell's three curves, never overshooting: standard, accelerate out, slow-fast-slow.
    readonly property int ease: Easing.OutCubic
    readonly property int easeIn: Easing.InCubic
    readonly property int sweep: Easing.InOutCubic
    // For the odd fixed length (the disc's turn): still scaled by motion.scale.
    function ms(v) { return Theme.ms(v) }
}
