// SharedBookRow: one audiobook that another device of the user makes (SharedBooks), for MakePage: how many chapters
// are made and which one is on its way, play, pause or go on, and the list of chapters to have more made.
import QtQuick
import QtQuick.Layouts
import Tympanicz

Rectangle {
    id: row
    required property var modelData
    property bool compact: false         // phones: the buttons are in the chapter list
    signal chaptersRequested(string itemId)

    height: 88
    radius: Theme.radiusSmall
    color: Theme.surface
    border.color: Theme.border

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing * 1.5
        Cover {
            Layout.preferredWidth: 64
            Layout.preferredHeight: 64
            source: row.modelData.serverId ? Abs.coverUrl(row.modelData.serverId) : ""
            fallbackText: row.modelData.title
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text { Layout.fillWidth: true; text: row.modelData.title; color: Theme.text; elide: Text.ElideRight }
            Text {
                Layout.fillWidth: true
                color: Theme.textMuted
                elide: Text.ElideRight
                text: [row.modelData.problem ? qsTr("Failed") : row.modelData.working ? qsTr("Making it") : row.modelData.stopped ? qsTr("Paused") : "",
                       row.modelData.made < row.modelData.count ? qsTr("%1 of %2 chapters").arg(row.modelData.made).arg(row.modelData.count) : qsTr("All chapters"),
                       row.modelData.online || !row.modelData.takes ? row.modelData.from : qsTr("%1 is off").arg(row.modelData.from)].filter(t => t).join(" · ")
            }
            TProgress { Layout.fillWidth: true; Layout.topMargin: 4; value: (row.modelData.made + row.modelData.progress) / Math.max(1, row.modelData.count) }
            TapHandler { onTapped: row.chaptersRequested(row.modelData.id) }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
        }
        TButton {
            visible: !row.compact && row.modelData.takes && (row.modelData.working || row.modelData.stopped)
            primary: row.modelData.stopped
            text: row.modelData.working ? qsTr("Pause") : qsTr("Resume")
            onClicked: SharedBooks.ask(row.modelData.key, row.modelData.working ? "pause" : "resume")
        }
        IconButton { iconName: "list-music"; tip: qsTr("Chapters…"); Accessible.name: tip; onClicked: row.chaptersRequested(row.modelData.id) }
        IconButton { visible: row.modelData.serverId.length > 0; iconName: "play"; tip: qsTr("Play"); Accessible.name: tip; onClicked: App.playItem(row.modelData.serverId, "") }
    }
}
