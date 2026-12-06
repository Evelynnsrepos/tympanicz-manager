// SettingsPage: theme choice, playback skip amounts, download storage, accounts, and the
// local Tympanicz profile with GDPR export / delete-all. Playback settings apply to both channels;
// the two-channel mode and ducking are the defaults the Mixer changes for the moment.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Tympanicz

ScrollView {
    id: page
    clip: true
    contentWidth: availableWidth

    component Section: Heading { level: 2; Layout.topMargin: Theme.spacing * 2 }
    component Label2: Text { color: Theme.textMuted; Layout.preferredWidth: 220 }
    // Playback settings are shared: write them to both channels' engines.
    function both(set) { set(Mixer.speech); set(Mixer.music) }

    ColumnLayout {
        width: page.availableWidth
        spacing: Theme.spacing

        Heading { level: 1; text: qsTr("Settings") }

        Section { text: qsTr("Appearance") }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            Repeater {
                model: Theme.available
                TButton {
                    required property var modelData
                    text: modelData.name
                    primary: Theme.path === modelData.path
                    onClicked: Theme.load(modelData.path)
                }
            }
        }
        RowLayout {
            Label2 { text: qsTr("Taskbar (desktop)") }
            TButton { text: qsTr("Dock left"); primary: !App.taskbarRight; onClicked: App.taskbarRight = false }
            TButton { text: qsTr("Dock right"); primary: App.taskbarRight; onClicked: App.taskbarRight = true }
        }
        ThemeEditor { Layout.fillWidth: true; Layout.topMargin: Theme.spacing }

        Section { text: qsTr("Playback") }
        RowLayout {
            Label2 { text: qsTr("Skip back (seconds)") }
            TSpinBox { from: 1; to: 600; value: Player.skipBackSeconds; editable: true; onValueModified: page.both(p => p.skipBackSeconds = value) }
        }
        RowLayout {
            Label2 { text: qsTr("Skip forward (seconds)") }
            TSpinBox { from: 1; to: 600; value: Player.skipForwardSeconds; editable: true; onValueModified: page.both(p => p.skipForwardSeconds = value) }
        }
        RowLayout {
            Label2 { text: qsTr("Sleep timer fade (seconds)") }
            TSpinBox { from: 0; to: 60; value: Player.sleep.fadeSeconds; editable: true; onValueModified: page.both(p => p.sleep.fadeSeconds = value) }
        }
        RowLayout {
            Label2 { text: qsTr("Crossfade between songs (seconds, 0 = off)") }
            TSpinBox { from: 0; to: 12; value: Mixer.music.songCrossfade; editable: true; onValueModified: Mixer.music.songCrossfade = value }
        }
        TCheckBox {
            text: qsTr("Lower music while an audiobook, podcast or read-aloud is speaking")
            checked: Mixer.duck
            onToggled: Mixer.duck = checked
        }
        RowLayout {
            Label2 { text: qsTr("Starting the other channel") }
            Chip { text: qsTr("Pauses this one"); on: Mixer.mode === "one"; onClicked: Mixer.mode = "one" }
            Chip { text: qsTr("Plays both together"); on: Mixer.mode === "both"; onClicked: Mixer.mode = "both" }
        }
        RowLayout {
            visible: Mixer.duck
            Label2 { text: qsTr("Music volume while speech plays (%)") }
            TSpinBox { from: 0; to: 100; stepSize: 5; value: Math.round(Mixer.duckLevel * 100); editable: true; onValueModified: Mixer.duckLevel = value / 100 }
        }

        Section { text: qsTr("Audio cleanup") }
        Repeater {
            model: [
                ["pitchCorrection", qsTr("Keep voices natural when changing speed (no chipmunk effect)")],
                ["voice", qsTr("Clearer voice: cut rumble and boxiness, lift speech")],
                ["leveler", qsTr("Even out volume: quiet and loud narrators sound alike")],
                ["denoise", qsTr("Reduce hum and hiss between words")],
                ["skipSilence", qsTr("Speed through long silences")]
            ]
            TCheckBox {
                required property var modelData
                visible: modelData[0] !== "pitchCorrection" || Player.cleanup.pitchCorrectionAvailable
                text: modelData[1]
                checked: Player.cleanup[modelData[0]]
                onToggled: page.both(p => p.cleanup[modelData[0]] = checked)
            }
        }

        TCheckBox {
            visible: Tray.available
            text: qsTr("Keep playing in the system tray when the window is closed")
            checked: Tray.closeToTray
            onToggled: Tray.closeToTray = checked
        }

        Section { text: qsTr("Downloads") }
        RowLayout {
            Label2 { text: qsTr("Storage limit (MB, 0 = none)") }
            TSpinBox { from: 0; to: 1000000; stepSize: 1024; value: Downloads.storageLimitMb; editable: true; onValueModified: Downloads.storageLimitMb = value }
        }
        TCheckBox {
            text: qsTr("Delete downloads when finished")
            checked: Downloads.autoDeleteFinished
            onToggled: Downloads.autoDeleteFinished = checked
        }

        Section { text: qsTr("Accounts") }
        Repeater {
            model: Abs.accounts
            RowLayout {
                required property var modelData
                required property int index
                Text { text: modelData.username + " @ " + modelData.server; color: modelData.current ? Theme.accent : Theme.text; Layout.fillWidth: true; elide: Text.ElideRight }
                TButton { text: qsTr("Switch"); visible: !modelData.current; onClicked: Abs.switchAccount(index) }
                TButton { text: qsTr("Sign out"); visible: modelData.current; onClicked: { Mixer.unloadAll(); Abs.logout() } }
            }
        }
        TButton { text: qsTr("Add another account"); onClicked: App.addingAccount = true }

        Heading { text: qsTr("Your Tympanicz profile") }
        RowLayout {
            Label2 { text: qsTr("Name") }
            TField { text: Profile.name; placeholderText: qsTr("Optional"); Layout.fillWidth: true; onEditingFinished: Profile.name = text }
        }
        Text {
            text: qsTr("Stored on this device (and on your own sync server if you link one). Nothing is sent to the Tympanicz project. Profile id: %1").arg(Profile.id)
            color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true
        }
        RowLayout {
            spacing: Theme.spacing
            TButton { text: qsTr("Export my data…"); onClicked: exportDataDialog.open() }
            TButton { text: qsTr("Delete all my data…"); onClicked: deleteDialog.open() }
        }
        Text { visible: Profile.status.length > 0; text: Profile.status; color: Theme.textMuted; Layout.fillWidth: true; wrapMode: Text.Wrap }

        Heading { text: qsTr("Sync server") }
        SyncSettings { Layout.fillWidth: true }
    }

    FileDialog {
        id: exportDataDialog
        title: qsTr("Export my data")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("JSON (*.json)")]
        onAccepted: Profile.exportData(selectedFile)
    }
    Dialog {
        id: deleteDialog
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Delete all my data?")
        standardButtons: Dialog.Cancel | Dialog.Yes
        palette.window: Theme.surface
        palette.windowText: Theme.text
        Text {
            width: 360
            wrapMode: Text.Wrap
            color: Theme.text
            text: qsTr("This removes your profile, settings, themes, downloads, saved logins and unsynced progress from this device, then closes Tympanicz. Data on your servers is not touched.")
        }
        onAccepted: App.deleteAllData()
    }
}
