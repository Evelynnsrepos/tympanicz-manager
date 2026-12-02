// Heading: tall condensed display text in the theme's display face, uppercase and tracked out.
// level 1 = giant page title, 2 = section title, 3 = small caps label (taskbar, captions).
import QtQuick

Text {
    property int level: 2
    color: level === 3 ? Theme.textMuted : Theme.text
    font.family: level === 3 ? Theme.fontFamily : Theme.displayFamily
    font.capitalization: Font.AllUppercase
    font.pixelSize: Theme.fontSize * (level === 1 ? 3.6 : level === 2 ? 1.6 : 0.95)
    font.letterSpacing: level === 1 ? 1 : level === 2 ? 1.5 : 2.5
    font.weight: level === 3 ? Font.Bold : Font.Normal
    lineHeight: 0.9
    elide: Text.ElideRight
}
