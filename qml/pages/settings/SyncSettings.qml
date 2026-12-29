// SyncSettings: settings section for the user's own tympanicz-sync server: link this profile
// or sign in, sync status, export or delete the server account, sign out.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Tympanicz

ColumnLayout {
    id: root
    spacing: Theme.spacing

    component Note: Text { color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }

    // Not linked: link (first device) or sign in (other devices).
    ColumnLayout {
        visible: !AccountSync.linked
        spacing: Theme.spacing
        Layout.fillWidth: true

        Note {
            text: qsTr("Control what plays on your computer from your phone, and sync your play queue, volume, settings, themes, trims, playback speeds, reading positions, played songs and audiobook requests between devices through a server you run yourself. Your logins for Audiobookshelf, the music server and Get music are kept there too, encrypted with your password, so on a new device you only sign in here. Downloads are not uploaded.")
        }
        TField { id: serverField; pasteButton: true; placeholderText: qsTr("Server address, e.g. https://sync.example.com"); Layout.fillWidth: true }
        TField { id: userField; pasteButton: true; placeholderText: qsTr("Username"); Layout.fillWidth: true }
        TField { id: passField; pasteButton: true; placeholderText: qsTr("Password (10+ characters)"); echoMode: TextInput.Password; Layout.fillWidth: true }
        TField { id: inviteField; pasteButton: true; placeholderText: qsTr("Invite code (only to link a new account)"); Layout.fillWidth: true }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton {
                text: qsTr("Link this profile")
                primary: true
                enabled: !AccountSync.busy && inviteField.text.length > 0
                onClicked: consentDialog.open()
            }
            TButton {
                text: qsTr("Sign in to existing account")
                enabled: !AccountSync.busy
                onClicked: AccountSync.signIn(serverField.text, userField.text, passField.text)
            }
        }
    }

    // Linked.
    ColumnLayout {
        visible: AccountSync.linked
        spacing: Theme.spacing
        Layout.fillWidth: true

        Text {
            text: qsTr("Synced as %1 on %2").arg(AccountSync.username).arg(AccountSync.server)
            color: Theme.text; elide: Text.ElideRight; Layout.fillWidth: true
        }
        Note { visible: Logins.saved.length > 0; text: qsTr("New devices that sign in here also get: %1").arg(Logins.saved.join(", ")) }
        Note { visible: !AccountSync.vaultOpen; text: qsTr("Type your sync password once, and new devices that sign in here are signed in to Audiobookshelf, your music server and Get music too.") }
        RowLayout {
            visible: !AccountSync.vaultOpen
            Layout.fillWidth: true
            spacing: Theme.spacing
            TField { id: vaultPass; pasteButton: true; placeholderText: qsTr("Sync password"); echoMode: TextInput.Password; Layout.fillWidth: true; onAccepted: vaultGo.clicked() }
            TButton { id: vaultGo; text: qsTr("Save my logins"); enabled: vaultPass.text.length > 0; onClicked: { AccountSync.openVault(vaultPass.text); vaultPass.text = "" } }
        }
        Note { visible: AccountSync.lastSync.length > 0; text: qsTr("Last sync: %1").arg(AccountSync.lastSync) }
        TCheckBox { text: qsTr("Use the same volume as my other devices"); checked: App.syncVolume; onToggled: App.syncVolume = checked }
        TCheckBox { text: qsTr("My other devices may control this one"); checked: OtherDevices.allowed; onToggled: OtherDevices.allowed = checked }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.spacing
            TButton { text: qsTr("Sync now"); enabled: !AccountSync.busy; onClicked: AccountSync.syncNow() }
            TButton { text: qsTr("Export server data…"); onClicked: serverExportDialog.open() }
            TButton { text: qsTr("Sign out"); onClicked: AccountSync.unlink() }
            TButton { text: qsTr("Delete account on server…"); onClicked: deleteServerDialog.open() }
        }
    }

    Note { visible: Logins.note.length > 0; text: Logins.note }
    Note { visible: AccountSync.status.length > 0; text: AccountSync.status }

    Dialog {
        id: consentDialog
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Upload this profile?")
        standardButtons: Dialog.Cancel | Dialog.Ok
        palette.window: Theme.surface
        palette.windowText: Theme.text
        Text {
            width: 380
            wrapMode: Text.Wrap
            color: Theme.text
            text: qsTr("This uploads to %1: your username, your profile name and id, your themes, mixed playlists, trims, playback speeds, audio cleanup choices, skip, crossfade, gapless and loudness settings, volume, your logins for Audiobookshelf, the music server and Get music (encrypted, only your password opens them), what you play now with its queue and this device's name, reading positions and Invidious address. If you make audiobooks, also their titles, chapters and progress, and the names of the files in your book folder. The server owner can see this data. You can export or delete it at any time.").arg(serverField.text)
        }
        onAccepted: AccountSync.linkProfile(serverField.text, inviteField.text, userField.text, passField.text)
    }
    FileDialog {
        id: serverExportDialog
        title: qsTr("Export server data")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("JSON (*.json)")]
        onAccepted: AccountSync.exportServerData(selectedFile)
    }
    Dialog {
        id: deleteServerDialog
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Delete your account on the server?")
        standardButtons: Dialog.Cancel | Dialog.Yes
        palette.window: Theme.surface
        palette.windowText: Theme.text
        ColumnLayout {
            width: 380
            Text {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Theme.text
                text: qsTr("Everything stored for you on %1 is deleted right away. Data on this device stays. Enter your password to confirm.").arg(AccountSync.server)
            }
            TField { id: deletePass; echoMode: TextInput.Password; Layout.fillWidth: true }
        }
        onAccepted: { AccountSync.deleteServerAccount(deletePass.text); deletePass.text = "" }
    }
}
