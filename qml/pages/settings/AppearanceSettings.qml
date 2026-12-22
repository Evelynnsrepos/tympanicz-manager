// AppearanceSettings: Settings › Appearance. Starts with the Quick look row (theme, five accent
// swatches, the type preset), then the full theme editor, then the desktop options (taskbar side,
// keep playing in the tray). Quick look also installs themes from a link (ThemeLinks) and holds the switch to follow the shell's colors.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: sec
    spacing: Theme.spacing

    Heading { level: 2; text: qsTr("Quick look") }
    SettingRow {
        label: qsTr("Theme")
        Repeater {
            model: Theme.available
            Chip { required property var modelData; width: Math.min(implicitWidth, parent.width); text: modelData.name; on: Theme.path === modelData.path; onClicked: Theme.load(modelData.path) }
        }
    }
    ThemeLinks { Layout.fillWidth: true }
    SettingRow {
        label: qsTr("Accent")
        Row {
            spacing: Theme.spacing
            Repeater {
                model: Theme.accentPresets   // [accent, text on it]; picking one writes the tokens
                Rectangle {
                    required property var modelData
                    readonly property bool on: Qt.colorEqual(Theme.accent, modelData[0])
                    width: Ui.touchMin; height: Ui.touchMin; radius: Ui.pill(width)
                    color: modelData[0]
                    border.color: on ? Theme.text : Theme.border
                    border.width: on ? 3 : 1
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: qsTr("Accent %1").arg(modelData[0])
                    TapHandler {
                        onTapped: {
                            Theme.setToken("colors", "accent", parent.modelData[0])
                            Theme.setToken("colors", "accentText", parent.modelData[1])
                            Theme.setToken("effects", "accentFromCover", false)
                        }
                    }
                }
            }
        }
    }
    SettingRow {
        label: qsTr("Type")
        Chip { text: qsTr("Tall"); on: Theme.typePreset === "tall"; onClicked: Theme.setTypePreset("tall") }
        Chip { text: qsTr("Round"); on: Theme.typePreset === "round"; onClicked: Theme.setTypePreset("round") }
        Chip { text: qsTr("Wide"); on: Theme.typePreset === "wide"; onClicked: Theme.setTypePreset("wide") }
    }
    SettingRow {
        label: qsTr("Reduce motion")
        Chip { text: qsTr("As the system"); on: Theme.reduceMotionSetting === "system"; onClicked: Theme.reduceMotionSetting = "system" }
        Chip { text: qsTr("On"); on: Theme.reduceMotionSetting === "on"; onClicked: Theme.reduceMotionSetting = "on" }
        Chip { text: qsTr("Off"); on: Theme.reduceMotionSetting === "off"; onClicked: Theme.reduceMotionSetting = "off" }
    }
    TCheckBox {
        text: qsTr("Allow flashes (the play flash and the page tear in Signal)")
        checked: Theme.flashesSetting
        onToggled: Theme.flashesSetting = checked
    }
    TCheckBox {
        visible: !Ui.phone
        text: qsTr("See-through window (the desktop shows through a little, in every theme)")
        checked: Theme.seeThroughWindow
        onToggled: Theme.seeThroughWindow = checked
    }
    // Live colors from Noctalia, matugen, pywal and the like (docs/SHELL-COLORS.md).
    TCheckBox {
        visible: ShellColors.available
        text: qsTr("Follow my desktop shell's colors (Noctalia, matugen, pywal)")
        checked: ShellColors.enabled
        onToggled: ShellColors.enabled = checked
    }
    SettingRow {
        visible: ShellColors.available && ShellColors.enabled
        label: qsTr("Color file")
        TField { width: parent.width; text: ShellColors.file; placeholderText: ShellColors.defaultFile; onAccepted: ShellColors.file = text }
        Chip { text: qsTr("Tympanicz template"); on: ShellColors.file === ShellColors.defaultFile; onClicked: ShellColors.file = ShellColors.defaultFile }
        Chip { text: qsTr("pywal / wallust"); on: ShellColors.file === ShellColors.pywalFile; onClicked: ShellColors.file = ShellColors.pywalFile }
        Text { width: parent.width; text: ShellColors.status; color: Theme.textMuted; wrapMode: Text.Wrap; visible: text.length > 0 }
    }

    Heading { level: 2; text: qsTr("Theme editor"); Layout.topMargin: Theme.spacing * 2 }
    ThemeEditor { Layout.fillWidth: true }

    Heading { level: 2; text: qsTr("Desktop"); Layout.topMargin: Theme.spacing * 2 }
    SettingRow {
        label: qsTr("Taskbar")
        Chip { text: qsTr("Dock left"); on: !App.taskbarRight; onClicked: App.taskbarRight = false }
        Chip { text: qsTr("Dock right"); on: App.taskbarRight; onClicked: App.taskbarRight = true }
    }
    TCheckBox {
        visible: Tray.available
        text: qsTr("Keep playing in the system tray when the window is closed")
        checked: Tray.closeToTray
        onToggled: Tray.closeToTray = checked
    }
}
