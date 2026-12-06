// ThemeEditor: live theme editing: background image (file or link, Imgur works), blur, dim,
// transparency, colors from image, accent from cover art, accent color, shape, decorations
// (waves, disc player, progress style, Signal's ticker, ring, pixel covers, grid, brackets), motion
// style, body and display fonts, and save / import / export. Every change previews immediately.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: ed
    spacing: Theme.spacing
    readonly property var t: Theme.tokens
    function tok(sec, key, def) { return t[sec] !== undefined && t[sec][key] !== undefined ? t[sec][key] : def }

    component Row2: RowLayout { Layout.fillWidth: true; spacing: Theme.spacing }
    component Name: Text { color: Theme.textMuted; Layout.preferredWidth: 200 }
    component TokenSlider: Seekbar {
        property string section
        property string key
        property real fallback: 0
        Layout.fillWidth: true
        value: ed.tok(section, key, fallback)
        onMoved: Theme.setToken(section, key, stepSize >= 1 ? Math.round(value) : value)
    }
    // One choice of several string values for a token, as chips: options = [[value, label], ...].
    component TokenChips: Repeater {
        property string section
        property string key
        property string current
        id: chips
        Chip { required property var modelData; text: modelData[1]; on: chips.current === modelData[0]
               onClicked: Theme.setToken(chips.section, chips.key, modelData[0]) }
    }
    component TokenCheck: TCheckBox {
        property string section
        property string key
        checked: ed.tok(section, key, false)
        onToggled: Theme.setToken(section, key, checked)
    }

    Row2 {
        Name { text: qsTr("Background image") }
        TField {
            id: imageField
            Layout.fillWidth: true
            placeholderText: qsTr("Paste an image link (Imgur works) or choose a file")
            text: ed.tok("background", "image", "")
            onAccepted: Theme.setToken("background", "image", text)
        }
        TButton { text: qsTr("Apply"); onClicked: Theme.setToken("background", "image", imageField.text) }
        TButton { text: qsTr("Browse…"); onClicked: imageDialog.open() }
        TButton { text: qsTr("Clear"); onClicked: Theme.setToken("background", "image", "") }
    }
    Row2 {
        Name { text: qsTr("Image fit") }
        TComboBox {
            readonly property var keys: ["cover", "tile", "center", "stretch"]
            model: [qsTr("Fill"), qsTr("Tile"), qsTr("Center"), qsTr("Stretch")]
            currentIndex: Math.max(0, keys.indexOf(Theme.backgroundFit))
            onActivated: Theme.setToken("background", "fit", keys[currentIndex])
        }
    }
    Row2 { Name { text: qsTr("Background blur") } TokenSlider { section: "effects"; key: "blurRadius"; from: 0; to: 64; stepSize: 1 } }
    Row2 { Name { text: qsTr("Image dimming") } TokenSlider { section: "background"; key: "dim"; fallback: 0.35; from: 0; to: 1 } }
    Row2 { Name { text: qsTr("Panel transparency") } TokenSlider { section: "effects"; key: "surfaceOpacity"; fallback: 1; from: 0.15; to: 1 } }
    Row2 { Name { text: qsTr("Window transparency") } TokenSlider { section: "effects"; key: "windowOpacity"; fallback: 1; from: 0.2; to: 1 } }
    Row2 { Name { text: qsTr("Corner radius") } TokenSlider { section: "shape"; key: "radius"; fallback: 12; from: 0; to: 32; stepSize: 1 } }
    Row2 { Name { text: qsTr("Font size") } TokenSlider { section: "font"; key: "size"; fallback: 14; from: 10; to: 22; stepSize: 1 } }
    Row2 {
        Name { text: qsTr("Font family") }
        TField { Layout.fillWidth: true; placeholderText: qsTr("System default"); text: ed.tok("font", "family", ""); onAccepted: Theme.setToken("font", "family", text) }
    }
    Row2 {
        Name { text: qsTr("Display font (titles)") }
        TField { Layout.fillWidth: true; placeholderText: qsTr("Same as font family. Bundled: League Gothic Condensed, Sofia Sans Extra Condensed"); text: ed.tok("font", "display", ""); onAccepted: Theme.setToken("font", "display", text) }
    }
    Row2 {
        Name { text: qsTr("Mode") }
        TButton { text: qsTr("Dark"); primary: Theme.dark; onClicked: Theme.setToken("", "mode", "dark") }
        TButton { text: qsTr("Light"); primary: !Theme.dark; onClicked: Theme.setToken("", "mode", "light") }
        TokenCheck { text: qsTr("Follow system colors (Qt/GTK)"); section: ""; key: "followSystem"; checked: ed.t.followSystem === true }
    }
    Row2 {
        Name { text: qsTr("Colors") }
        TokenCheck { text: qsTr("Generate from background image"); section: "background"; key: "paletteFromImage" }
        TButton { text: qsTr("Regenerate now"); enabled: Theme.backgroundImage.length > 0; onClicked: Theme.colorsFromImage() }
    }
    Row2 {
        Name { text: qsTr("Accent") }
        Rectangle { width: 28; height: 28; radius: Ui.pill(28); color: Theme.accent; border.color: Theme.border }
        TButton { text: qsTr("Pick color…"); onClicked: colorDialog.open() }
        TokenCheck { text: qsTr("Take accent from the playing cover"); section: "effects"; key: "accentFromCover" }
    }
    Row2 {
        Name { text: qsTr("Decorations") }
        TokenCheck { text: qsTr("Wave shapes"); section: "effects"; key: "waves" }
        TokenCheck { text: qsTr("Spinning disc player"); section: "effects"; key: "discCover" }
        TokenCheck { text: qsTr("Segment ring"); section: "effects"; key: "ring" }
    }
    Row2 {
        Name { text: "" }
        TokenCheck { text: qsTr("Pixel covers"); section: "effects"; key: "pixelCovers" }
        TokenCheck { text: qsTr("Dot grid"); section: "decor"; key: "grid" }
        TokenCheck { text: qsTr("Hover brackets"); section: "decor"; key: "brackets" }
        TokenCheck { text: qsTr("Flash on play"); section: "effects"; key: "flood" }
    }
    Row2 {
        Name { text: qsTr("Wave zone") }
        TokenChips { section: "decor"; key: "band"; current: Theme.band
                     model: [["waves", qsTr("Waves")], ["ticker", qsTr("Ticker band")], ["off", qsTr("Nothing")]] }
    }
    Row2 {
        Name { text: qsTr("Progress bars") }
        TokenChips { section: "effects"; key: "progress"; current: Theme.progressStyle
                     model: [["wave", qsTr("Wave")], ["segments", qsTr("Segments")], ["line", qsTr("Line")]] }
    }
    Row2 {
        Name { text: qsTr("Motion") }
        TokenChips { section: "motion"; key: "style"; current: Theme.motionStyle
                     model: [["glide", qsTr("Glide")], ["signal", qsTr("Signal (cuts)")]] }
    }
    Row2 { Name { text: qsTr("Accent glow") } TokenSlider { section: "effects"; key: "glow"; fallback: 0; from: 0; to: 1 } }
    Row2 { Name { text: qsTr("Tile roundness") } TokenSlider { section: "shape"; key: "radiusLarge"; fallback: Theme.radius; from: 0; to: 48; stepSize: 1 } }
    Row2 {
        Name { text: qsTr("Save as") }
        TField { id: saveName; Layout.fillWidth: true; placeholderText: qsTr("My theme"); text: Theme.name }
        TButton { text: qsTr("Save"); primary: true; onClicked: Theme.saveAs(saveName.text) }
        TButton { text: qsTr("Import…"); onClicked: importDialog.open() }
        TButton { text: qsTr("Export…"); onClicked: exportDialog.open() }
    }
    Text { visible: Theme.status.length > 0; text: Theme.status; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }

    FileDialog {
        id: imageDialog
        title: qsTr("Choose a background image")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.webp *.gif *.bmp)")]
        onAccepted: Theme.setToken("background", "image", selectedFile.toString())
    }
    FileDialog {
        id: importDialog
        title: qsTr("Import theme")
        nameFilters: [qsTr("Tympanicz themes (*.json)")]
        onAccepted: Theme.importTheme(selectedFile.toString())
    }
    FileDialog {
        id: exportDialog
        title: qsTr("Export theme")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("Tympanicz themes (*.json)")]
        onAccepted: Theme.exportTheme(selectedFile.toString())
    }
    ColorDialog {
        id: colorDialog
        selectedColor: Theme.accent
        onAccepted: {
            const c = selectedColor
            const lum = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b
            Theme.setToken("colors", "accent", c.toString())
            Theme.setToken("colors", "accentText", lum > 0.55 ? "#15131b" : "#f4f2fa")
            Theme.setToken("effects", "accentFromCover", false)
        }
    }
}
