// ContinuePill: goes on with what this or another device played last (Handoff): a play button with the title
// and where it was, and a small one to put it away.
import QtQuick
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: pill
    required property var modelData    // one of Handoff.offers
    height: Ui.touchMin + Theme.spacing
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border
    RowLayout {
        anchors { fill: parent; margins: Theme.spacing * 0.6 }
        spacing: Theme.spacing
        Cover { Layout.preferredWidth: height; Layout.fillHeight: true; source: pill.modelData.cover; fallbackText: pill.modelData.title }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Text { Layout.fillWidth: true; text: pill.modelData.title; color: Theme.text; elide: Text.ElideRight }
            Text {
                Layout.fillWidth: true
                text: (pill.modelData.device.length > 0 ? qsTr("Continue from %1").arg(pill.modelData.device) : qsTr("Continue where you left off"))
                      + (pill.modelData.position > 5 ? " · " + App.formatTime(pill.modelData.position) : "")
                color: Theme.textMuted
                font.pixelSize: Theme.fontSize * 0.85
                elide: Text.ElideRight
            }
        }
        IconButton { iconName: "play"; tip: qsTr("Continue"); Accessible.name: tip; onClicked: Handoff.take(pill.modelData.channel) }
        IconButton { iconName: "x"; tip: qsTr("Hide"); Accessible.name: tip; onClicked: Handoff.dismiss(pill.modelData.channel) }
    }
}
