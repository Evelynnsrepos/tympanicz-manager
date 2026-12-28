// SetupPage: first-run flow. 1) create the local Tympanicz account (optionally link it to the user's
// own sync server), 2) sign in to Audiobookshelf, 3) connect the music server (Navidrome + Get music).
// Every server step can be skipped and done later in Settings / Music.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    property int step: 0
    readonly property var titles: [qsTr("Create your account"), qsTr("Audiobookshelf"), qsTr("Music server")]

    component Note: Text { color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true; font.pixelSize: Theme.fontSize }
    component Error: Text { color: Theme.accentAlt; wrapMode: Text.Wrap; Layout.fillWidth: true; visible: text.length > 0 }

    // Move on once the Audiobookshelf sign-in on step 2 succeeds.
    Connections {
        target: Abs
        function onSessionChanged() { if (page.step === 1 && Abs.loggedIn) page.step = 2 }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: Math.max(height, card.height + Theme.spacing * 4)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Rectangle {
            id: card
            anchors.horizontalCenter: parent.horizontalCenter
            y: Math.max(Theme.spacing * 2, (flick.height - height) / 2)
            width: Math.min(flick.width - Theme.spacing * 4, 460)
            height: form.implicitHeight + Theme.spacing * 6
            radius: Theme.radius
            color: Theme.surface
            border.color: Theme.border

            ColumnLayout {
                id: form
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Theme.spacing * 3
                spacing: Theme.spacing * 1.5

                Heading { level: 1; text: "Tympanicz"; color: Theme.accent }
                Note { text: qsTr("Step %1 of 3").arg(page.step + 1) }
                Heading { level: 2; text: page.titles[page.step]; Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2 }

                // 1) Local account
                ColumnLayout {
                    visible: page.step === 0
                    spacing: Theme.spacing * 1.5
                    Layout.fillWidth: true
                    Note { text: qsTr("Is Tympanicz set up on another device already? Bring everything over with one code.") }
                    TButton { Layout.fillWidth: true; text: qsTr("Set up with a code"); onClicked: Nav.setUp() }
                    Heading { level: 3; text: qsTr("Or start here") }
                    Note { text: qsTr("Your account lives on this device. No email, nothing is sent to the Tympanicz project. You can link it to a sync server you run yourself, now or later.") }
                    TField { id: nameField; Layout.fillWidth: true; placeholderText: qsTr("Your name"); text: Profile.name; inputMethodHints: Qt.ImhNone }
                    TCheckBox { id: useSync; text: qsTr("I have my own Tympanicz sync server") }
                    SyncSettings { visible: useSync.checked; Layout.fillWidth: true }
                    TButton {
                        Layout.fillWidth: true
                        primary: true
                        enabled: nameField.text.trim().length > 0
                        text: qsTr("Create account")
                        onClicked: { Profile.name = nameField.text.trim(); page.step = 1 }
                    }
                }

                // 2) Audiobookshelf
                ColumnLayout {
                    visible: page.step === 1
                    spacing: Theme.spacing * 1.5
                    Layout.fillWidth: true
                    Note { text: qsTr("Sign in to your Audiobookshelf server for audiobooks, podcasts and ebooks. At home you can type just the address and port, like 192.168.1.5:13378.") }
                    TField { id: absUrl; pasteButton: true; Layout.fillWidth: true; placeholderText: "https://abs.example.com"; inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText }
                    TField { id: absUser; pasteButton: true; Layout.fillWidth: true; placeholderText: qsTr("Username") }
                    TField { id: absPass; pasteButton: true; Layout.fillWidth: true; placeholderText: qsTr("Password"); echoMode: TextInput.Password; onAccepted: absGo.clicked() }
                    Error { text: Abs.error }
                    Note { visible: Abs.loggedIn; text: qsTr("Signed in as %1").arg(Abs.username) }
                    TButton {
                        id: absGo
                        Layout.fillWidth: true
                        primary: true
                        enabled: !Abs.busy && absUrl.text.length > 0 && absUser.text.length > 0
                        text: Abs.busy ? qsTr("Signing in…") : qsTr("Sign in")
                        onClicked: Abs.login(absUrl.text, absUser.text, absPass.text)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        TButton { text: qsTr("Back"); onClicked: page.step = 0 }
                        Item { Layout.fillWidth: true }
                        TButton { text: Abs.loggedIn ? qsTr("Next") : qsTr("Skip for now"); onClicked: page.step = 2 }
                    }
                }

                // 3) Music server: Navidrome for listening, tympanicz-fetch for "Get music".
                ColumnLayout {
                    visible: page.step === 2
                    spacing: Theme.spacing * 1.5
                    Layout.fillWidth: true
                    Note { text: qsTr("Your Navidrome (or other Subsonic) server plays your music. Usually http://<server>:4533.") }
                    Note { visible: Navidrome.signedIn; text: qsTr("Connected as %1 @ %2").arg(Navidrome.username).arg(Navidrome.serverUrl) }
                    TField { id: ndUrl; pasteButton: true; visible: !Navidrome.signedIn; Layout.fillWidth: true; placeholderText: "192.168.178.60:4533"; inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText }
                    TField { id: ndUser; pasteButton: true; visible: !Navidrome.signedIn; Layout.fillWidth: true; placeholderText: qsTr("Username") }
                    TField { id: ndPass; pasteButton: true; visible: !Navidrome.signedIn; Layout.fillWidth: true; placeholderText: qsTr("Password"); echoMode: TextInput.Password; onAccepted: ndGo.clicked() }
                    Error { visible: !Navidrome.signedIn && text.length > 0; text: Navidrome.error }
                    TButton {
                        id: ndGo
                        visible: !Navidrome.signedIn
                        Layout.fillWidth: true
                        primary: true
                        enabled: !Navidrome.busy && ndUrl.text.length > 0 && ndUser.text.length > 0
                        text: Navidrome.busy ? qsTr("Connecting…") : qsTr("Connect music server")
                        onClicked: Navidrome.signIn(ndUrl.text, ndUser.text, ndPass.text)
                    }

                    Note { text: qsTr("Optional: the Get music service (tympanicz-fetch), usually http://<server>:8765, with the FETCH_TOKEN from its .env file.") }
                    Note { visible: Fetch.configured; text: qsTr("Get music: %1").arg(Fetch.serverUrl) }
                    TField { id: fUrl; pasteButton: true; Layout.fillWidth: true; text: Fetch.serverUrl; placeholderText: "192.168.178.60:8765"; inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText }
                    TField { id: fToken; pasteButton: true; Layout.fillWidth: true; placeholderText: qsTr("FETCH_TOKEN"); echoMode: TextInput.Password }

                    RowLayout {
                        Layout.fillWidth: true
                        TButton { text: qsTr("Back"); onClicked: page.step = 1 }
                        Item { Layout.fillWidth: true }
                        TButton {
                            primary: true
                            text: qsTr("Finish")
                            onClicked: {
                                if (fUrl.text.length > 0 && fToken.text.length > 0)
                                    Fetch.configure(fUrl.text, fToken.text)
                                App.setupDone = true
                            }
                        }
                    }
                }
            }
        }
    }
}
