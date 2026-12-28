// StatsPage: listening stats from the server: total time, today, streak, last 7 days, top items. Also the
// door to the yearly wrapped (qml/wrapped).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

PageScaffold {
    id: page
    title: qsTr("Stats")
    subtitle: qsTr("Listening")
    readonly property var s: Abs.stats
    onVisibleChanged: if (visible && Abs.online) Abs.fetchStats()
    // The yearly wrapped also has what a music server and this device know, so it is offered without Audiobookshelf too.
    toolbar: Component {
        Flow {
            TButton {
                iconName: "audio-lines"
                text: qsTr("Your year, wrapped")
                onClicked: Nav.wrapped()
            }
        }
    }
    function hours(sec) { return sec >= 3600 ? qsTr("%1 h %2 min").arg(Math.floor(sec / 3600)).arg(Math.floor(sec % 3600 / 60)) : qsTr("%1 min").arg(Math.round(sec / 60)) }

    component Tile: Rectangle {
        property string label
        property string value
        Layout.fillWidth: true
        Layout.preferredHeight: 96
        radius: Theme.radius
        color: Theme.surface
        border.color: Theme.border
        Column {
            anchors.centerIn: parent
            spacing: 4
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: parent.parent.value; color: Theme.accent; font.family: Theme.displayFamily; font.pixelSize: Theme.fontSize * 2.6 }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: parent.parent.label; color: Theme.textMuted }
        }
    }

    StateView {
        anchors.fill: parent
        mode: !Abs.online ? "offline" : page.s.totalTime === undefined ? "loading" : page.s.totalTime === 0 ? "empty" : ""
        text: mode === "offline" ? qsTr("Stats need a connection to your server.") : qsTr("Listen to something to start your stats.")
    }
    ScrollView {
        id: scroll
        anchors.fill: parent
        visible: Abs.online && page.s.totalTime > 0
        clip: true
        contentWidth: availableWidth
        ColumnLayout {
            width: scroll.availableWidth
            spacing: Theme.spacing * 2
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacing * 2
                Tile { label: qsTr("Total"); value: page.hours(page.s.totalTime || 0) }
                Tile { label: qsTr("Today"); value: page.hours(page.s.today || 0) }
                Tile { label: qsTr("Day streak"); value: String(page.s.streakDays || 0) }
            }

            Heading { text: qsTr("Last 7 days") }
            Row {
                id: chart
                Layout.fillWidth: true
                height: 140
                spacing: Theme.spacing
                readonly property var week: page.s.week || []
                readonly property real maxSec: Math.max(1, ...week.map(d => d.seconds))
                Repeater {
                    model: chart.week
                    Column {
                        required property var modelData
                        width: (chart.width - chart.spacing * 6) / 7
                        height: chart.height
                        spacing: 4
                        Item {
                            width: parent.width
                            height: parent.height - 24
                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: Math.max(2, parent.height * modelData.seconds / chart.maxSec)
                                radius: Theme.radiusSmall
                                color: Theme.accent
                            }
                        }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.label; color: Theme.textMuted }
                    }
                }
            }

            Heading { text: qsTr("Most listened") }
            Repeater {
                model: page.s.top || []
                RowLayout {
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Text { text: (index + 1) + "."; color: Theme.textMuted; Layout.preferredWidth: 24 }
                    Text { Layout.fillWidth: true; text: modelData.title + (modelData.author ? " – " + modelData.author : ""); color: Theme.text; elide: Text.ElideRight }
                    Text { text: page.hours(modelData.seconds); color: Theme.textMuted }
                }
            }
        }
    }
}
