// SettingsPage: the Settings destination (MAP.md): a list of sections on the left (with the
// taskbar's accent line) and the open section on the right. Phones show the list, then the section
// full-screen with a back arrow. Sections live in qml/pages/settings/: Account & data,
// Connections, Playback (with two channels and downloads), Read4U (computers only), Appearance, plus About here.
import QtQuick
import QtQuick.Layouts
import Tympanicz

PageScaffold {
    id: page
    objectName: "settingsPage"
    property string section: compact ? "" : "account"
    function open(s) { section = s }
    onCompactChanged: if (!compact && section === "") section = "account"   // turned sideways: never an empty pane
    readonly property var place: ({ section: section })   // for the phone's Back (BackTrail)
    function show(p) { section = p.section }

    readonly property var sections: [["account", qsTr("Account & data"), "user-round"], ["connections", qsTr("Connections"), "link"],
                                     ["playback", qsTr("Playback"), "audio-lines"], ["read4u", "Read4U", "mic"], ["appearance", qsTr("Appearance"), "sliders-horizontal"],
                                     ["about", qsTr("About"), "info"]].filter(s => s[0] !== "read4u" || (Qt.platform.os !== "android" && Qt.platform.os !== "ios"))
    readonly property var components: ({ account: accountC, connections: connectionsC, playback: playbackC, read4u: read4uC,
                                         appearance: appearanceC, about: aboutC })
    title: qsTr("Settings")
    subtitle: compact && section.length ? sections.find(s => s[0] === section)[1] : ""

    Component { id: accountC; AccountSettings {} }
    Component { id: connectionsC; ConnectionSettings {} }
    Component { id: playbackC; PlaybackSettings {} }
    Component { id: read4uC; Read4USettings {} }
    Component { id: appearanceC; AppearanceSettings {} }
    Component {
        id: aboutC
        ColumnLayout {
            spacing: Theme.spacing
            Heading { level: 2; text: "Tympanicz " + Qt.application.version }
            Text { Layout.fillWidth: true; wrapMode: Text.Wrap; color: Theme.textMuted
                   text: qsTr("Audiobooks, podcasts and music from your own servers. No accounts with us, no tracking.") }
            Text { Layout.fillWidth: true; wrapMode: Text.Wrap; color: Theme.textMuted
                   text: qsTr("Icons: Lucide (ISC). Fonts: League Gothic and Sofia Sans (OFL). QR reader: ZXing-C++ (Apache 2.0). Built with Qt (LGPL).") }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: Theme.spacing * 3

        // Section list: hidden on phones while a section is open.
        Flickable {
            visible: !page.compact || page.section === ""
            Layout.preferredWidth: page.compact ? page.width : 240
            Layout.fillHeight: true
            contentHeight: list.height
            interactive: contentHeight > height
            clip: interactive
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: list
                width: parent.width
                spacing: 2
                Repeater {
                    model: page.sections
                    Item {
                        id: entry
                        required property var modelData
                        readonly property bool on: page.section === modelData[0]
                        width: parent.width
                        height: Ui.touchMin + 4
                        Rectangle {
                            anchors { left: parent.left; verticalCenter: parent.verticalCenter }
                            width: 3; height: entry.on ? parent.height * 0.6 : 0; radius: 1.5
                            color: Theme.accent
                            Behavior on height { NumberAnimation { duration: Motion.durMedium; easing.type: Motion.ease } }
                        }
                        Row {
                            anchors { left: parent.left; leftMargin: Theme.spacing * 1.2; verticalCenter: parent.verticalCenter }
                            spacing: Theme.spacing
                            Icon { anchors.verticalCenter: parent.verticalCenter; name: entry.modelData[2]; color: entry.on ? Theme.accent : Theme.textMuted }
                            Heading { anchors.verticalCenter: parent.verticalCenter; level: 3; text: entry.modelData[1]; color: entry.on ? Theme.text : Theme.textMuted }
                        }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: page.open(entry.modelData[0]) }
                        Accessible.role: Accessible.PageTab
                        Accessible.name: modelData[1]
                        Accessible.onPressAction: page.open(modelData[0])
                    }
                }
            }
        }

        // The open section, scrolling on its own.
        Item {
            visible: page.section !== ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            IconButton {
                id: back
                visible: page.compact
                iconName: "arrow-left"; tip: qsTr("All settings"); Accessible.name: tip
                onClicked: page.section = ""
            }
            Flickable {
                anchors { fill: parent; topMargin: back.visible ? back.height : 0 }
                contentHeight: loader.height + Theme.spacing * 4
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                Loader {
                    id: loader
                    width: parent.width
                    sourceComponent: page.section ? page.components[page.section] : null
                }
            }
        }
    }
}
