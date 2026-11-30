// Main window: applies theme tokens (colors, opacity, radius) and shows the placeholder
// desktop layout. Will pick the desktop or mobile shell by screen size in step 2/3.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1100
    height: 720
    visible: true
    title: "Tympanicz"
    color: "transparent"
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontSize

    // Background as its own item so windowOpacity fades only the backdrop, not the content.
    Rectangle {
        anchors.fill: parent
        color: Theme.background
        opacity: Theme.windowOpacity
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing * 2
        spacing: Theme.spacing * 2

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 220
            radius: Theme.radius
            color: Theme.surface
            border.color: Theme.border

            Column {
                anchors.fill: parent
                anchors.margins: Theme.spacing * 2
                spacing: Theme.spacing

                Label { text: "Tympanicz"; color: Theme.accent; font.pixelSize: Theme.fontSize * 1.6; font.bold: true }
                Repeater {
                    model: ["Home", "Audiobooks", "Podcasts", "Music", "Ebooks", "Downloads"]
                    Label { text: modelData; color: Theme.text; padding: Theme.spacing / 2 }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radius
            color: Theme.surfaceAlt
            border.color: Theme.border

            Column {
                anchors.centerIn: parent
                spacing: Theme.spacing * 2

                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Connect to your Audiobookshelf server"
                    color: Theme.text
                    font.pixelSize: Theme.fontSize * 1.3
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Theme: " + Theme.name
                    color: Theme.textMuted
                }
                Button {
                    id: themeButton
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: Theme.dark ? "Switch to light" : "Switch to dark"
                    onClicked: Theme.load(Theme.dark ? ":/qt/qml/Tympanicz/themes/default-light.json"
                                                     : ":/qt/qml/Tympanicz/themes/default-dark.json")
                    contentItem: Label { text: themeButton.text; color: Theme.accentText; horizontalAlignment: Text.AlignHCenter }
                    background: Rectangle { radius: Theme.radiusSmall; color: Theme.accent }
                }
            }
        }
    }
}
