// SetupSheet: sets up a phone from the computer, or the other way round, with one QR code (Transfer): pick a direction or
// scan, compare the name and number on both screens, confirm, and see what works now. Closing it stops everything.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

TaskSheet {
    id: sheet
    title: qsTr("Setup code")
    closePolicy: Transfer.state === "idle" || Transfer.state === "done" ? Popup.CloseOnEscape | Popup.CloseOnPressOutside : Popup.CloseOnEscape
    onClosed: Transfer.stop()

    component Line: Text { Layout.fillWidth: true; wrapMode: Text.Wrap; color: Theme.textMuted; font.pixelSize: Theme.fontSize }
    component Wide: TButton { Layout.fillWidth: true }

    Flickable {
        width: parent.width
        height: Math.min(column.implicitHeight, Ui.windowHeight * 0.72)
        contentHeight: column.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: Theme.spacing * 1.2

            // Pick what to do
            ColumnLayout {
                visible: Transfer.state === "idle"
                Layout.fillWidth: true
                spacing: Theme.spacing * 1.2
                Line { text: qsTr("Brings your servers with their logins, settings, themes and mixed playlists from one device to the other. It goes directly between them, encrypted.") }
                Line {
                    visible: Transfer.canScan
                    text: qsTr("On the other device, open Settings > Account & data > Set up with a code. If the app is new there, the button is on its first page. Choose there which way it goes, then scan the code here.")
                }
                Wide { visible: Transfer.canScan; primary: true; text: qsTr("Scan the code"); onClicked: Transfer.openCamera() }
                Line { visible: Transfer.canScan; text: qsTr("Or show a code here, for another phone to scan:") }
                Wide { visible: App.setupDone; primary: !Transfer.canScan; text: qsTr("Send my setup to another device"); onClicked: Transfer.show(true) }
                Wide { primary: !Transfer.canScan && !App.setupDone; text: qsTr("Get the setup from another device"); onClicked: Transfer.show(false) }
            }

            // The code
            ColumnLayout {
                visible: Transfer.state === "code"
                Layout.fillWidth: true
                spacing: Theme.spacing * 1.2
                Line {
                    color: Theme.text
                    text: Transfer.gives ? qsTr("On your phone, open Tympanicz, tap Set up with a code, then Scan the code.")
                                         : qsTr("On the phone that is set up already, open Settings > Account & data > Set up with a code, then Scan the code.")
                }
                Image {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.min(column.width, 320, Ui.windowHeight * 0.45)
                    Layout.preferredHeight: Layout.preferredWidth
                    source: Transfer.code
                    smooth: false
                    fillMode: Image.PreserveAspectFit
                    Accessible.role: Accessible.Graphic
                    Accessible.name: qsTr("QR code")
                }
                Line { text: qsTr("Both devices have to be in the same home network. The code works once, for 3 minutes.") }
            }

            // The camera
            ColumnLayout {
                visible: Transfer.state === "camera"
                Layout.fillWidth: true
                Loader {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(width, Ui.windowHeight * 0.55)
                    active: Transfer.state === "camera"
                    source: active ? Qt.resolvedUrl("CodeScanner.qml") : ""
                }
                Line { text: qsTr("Point the camera at the code on the other device.") }
            }

            Line { visible: Transfer.state === "searching"; color: Theme.text; text: qsTr("Connecting to the other device…") }

            // The right one?
            ColumnLayout {
                visible: Transfer.state === "confirm" || Transfer.state === "waiting"
                Layout.fillWidth: true
                spacing: Theme.spacing * 1.2
                Heading { Layout.fillWidth: true; level: 2; text: Transfer.otherName }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: Transfer.number
                    color: Theme.accent
                    font { family: Theme.displayFamily; pixelSize: Theme.fontSize * 4; letterSpacing: Theme.spacing }
                    Accessible.name: qsTr("Number: %1").arg(text)
                }
                Line { color: Theme.text; text: qsTr("Does the other device show the same number?") }
                Line {
                    text: Transfer.gives ? qsTr("It gets your logins, and with them access to your servers.")
                        : App.setupDone ? qsTr("The logins, settings and theme on this device are replaced by those from there. Downloads stay.")
                        : qsTr("This device gets the logins, settings and theme from there.")
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: Transfer.state === "confirm"
                    TButton { text: qsTr("Cancel"); onClicked: sheet.close() }
                    Wide { primary: true; text: Transfer.gives ? qsTr("Same number, send") : qsTr("Same number, get it"); onClicked: Transfer.confirm() }
                }
                Line { visible: Transfer.state === "waiting"; color: Theme.text; text: qsTr("Now confirm it on the other device.") }
            }

            Line { visible: Transfer.state === "moving"; color: Theme.text; text: qsTr("Moving your setup…") }

            // How it went
            ColumnLayout {
                visible: Transfer.state === "done"
                Layout.fillWidth: true
                spacing: Theme.spacing * 1.2
                Line { color: Theme.text; text: Transfer.gives ? qsTr("Done. %1 has now:").arg(Transfer.otherName) : qsTr("Done. This device has now:") }
                Line { color: Theme.text; text: Transfer.got.map(t => "✓ " + t).join("\n") }
                Line { visible: Transfer.todo.length > 0; color: Theme.text; font.bold: true; text: Transfer.gives ? qsTr("Still to do there:") : qsTr("Still to do here:") }
                Repeater { model: Transfer.todo; Line { required property string modelData; text: modelData } }
                Line { visible: !Transfer.gives; text: qsTr("Some playback settings count from the next start of the app.") }
                Wide { primary: true; text: qsTr("Close"); onClicked: sheet.close() }
            }

            ColumnLayout {
                visible: Transfer.state === "failed"
                Layout.fillWidth: true
                spacing: Theme.spacing * 1.2
                Line { color: Theme.text; text: Transfer.problem }
                Wide { primary: true; text: qsTr("Try again"); onClicked: Transfer.stop() }
            }
        }
    }
}
