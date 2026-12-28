// Heading: display text in the theme's display face, uppercase (tracked out for tall faces, heavy for wide).
// level 1 = giant page title, 2 = section title, 3 = small caps label (taskbar, captions).
import QtQuick

Text {
    property int level: 2
    color: level === 3 ? Theme.textMuted : Theme.text
    font.family: level === 3 ? Theme.fontFamily : Theme.displayFamily
    font.capitalization: Font.AllUppercase
    font.pixelSize: Theme.fontSize * (level === 1 ? (Ui.low ? (Ui.wide ? 1.7 : 2.2) : Ui.wide ? (Ui.windowClass === "compact" ? 2.4 : 3.4) : 3.6)
                                      : level === 2 ? (Ui.wide ? 1.4 : 1.6) : 0.95)
    // Wide page titles wrap to two lines instead of eliding on narrow screens.
    wrapMode: Ui.wide && level === 1 ? Text.WordWrap : Text.NoWrap
    maximumLineCount: Ui.wide && level === 1 ? 2 : 1
    // Expanded faces are already wide: no tracking, heavy weights, smaller sizes.
    font.letterSpacing: Ui.wide ? 0 : level === 1 ? 1 : level === 2 ? 1.5 : 2.5
    font.weight: level === 3 ? Font.Bold : Ui.wide ? (level === 1 ? Font.Black : Font.ExtraBold) : Font.Normal
    lineHeight: Ui.wide ? 1 : 0.9
    elide: Text.ElideRight
}
