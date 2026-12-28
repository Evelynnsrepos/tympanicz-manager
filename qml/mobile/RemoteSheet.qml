// RemoteSheet: this phone as the remote for the user's other devices (OtherDevices): which device, what plays
// there with seek, transport and volume, what is up next, and moving it here or there. Says what is missing when
// no device can be reached.
import QtQuick
import QtQuick.Controls
import Tympanicz

TaskSheet {
    id: sheet
    title: qsTr("Other devices")
    readonly property var there: OtherDevices.current
    readonly property bool found: !!there.id
    readonly property bool loaded: found && !!there.loaded
    readonly property bool canSend: found && Player.loaded && !Player.itemId.startsWith("tts_")

    // Everything scrolls together, so it can be reached on a small screen.
    Flickable {
        id: list
        width: parent.width
        height: Math.min(contentHeight, sheet.parent ? sheet.parent.height * 0.9 - Theme.spacing * 12 : contentHeight)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: body.implicitHeight
        ScrollBar.vertical: ScrollBar {}
        Column {
            id: body
            width: list.width
            spacing: Theme.spacing
            bottomPadding: Theme.spacing

            // Nobody there: why, and what to do.
            Text {
                visible: !sheet.found
                width: parent.width
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: !AccountSync.linked ? qsTr("To control your computer from here, sign in to your own sync server on both devices, under Settings › Account & data.")
                    : OtherDevices.outdated ? qsTr("Your sync server is too old for this. Update it, then open the app again.")
                    : !OtherDevices.connected ? qsTr("Your sync server can't be reached right now.")
                    : qsTr("No other device is on. Open Tympanicz on your computer and sign in to the same sync server there. It shows up here by itself.")
            }
            TButton {
                visible: !sheet.found && !AccountSync.linked
                text: qsTr("Open settings")
                onClicked: { sheet.close(); Nav.go("settings") }
            }

            Flow {
                visible: OtherDevices.devices.length > 1
                width: parent.width
                spacing: Theme.spacing * 0.6
                Repeater {
                    model: OtherDevices.devices
                    Chip {
                        required property var modelData
                        width: Math.min(implicitWidth, sheet.availableWidth)
                        text: modelData.name
                        iconName: modelData.playing ? "volume-2" : ""
                        on: modelData.id === sheet.there.id
                        onClicked: OtherDevices.select(modelData.id)
                    }
                }
            }

            Text {
                visible: sheet.found && !sheet.loaded
                width: parent.width
                wrapMode: Text.Wrap
                color: Theme.textMuted
                text: qsTr("Nothing is playing on %1.").arg(sheet.there.name || "")
            }

            Row {
                visible: sheet.loaded
                width: parent.width
                spacing: Theme.spacing * 1.2
                Cover { id: art; width: 84; height: 84; source: sheet.there.cover || ""; fallbackText: sheet.there.title || "" }
                Column {
                    width: parent.width - art.width - parent.spacing
                    anchors.verticalCenter: parent.verticalCenter
                    Text { visible: OtherDevices.devices.length === 1; width: parent.width; text: sheet.there.name || ""; color: Theme.accent; font.pixelSize: Theme.fontSize * 0.85; elide: Text.ElideRight }
                    Heading { width: parent.width; level: 3; text: sheet.there.title || ""; elide: Text.ElideRight }
                    Text { width: parent.width; text: sheet.there.chapter || sheet.there.author || ""; color: Theme.textMuted; elide: Text.ElideRight }
                }
            }
            Column {
                visible: sheet.loaded
                width: parent.width
                Seekbar {
                    id: seek
                    width: parent.width
                    wavy: true
                    to: Math.max(1, sheet.there.duration || 0)
                    Binding on value { when: !seek.pressed; value: OtherDevices.position }
                    onPressedChanged: if (!pressed) OtherDevices.send("seek", value)
                    Accessible.name: qsTr("Position")
                }
                Item {
                    width: parent.width
                    height: at.implicitHeight
                    Text { id: at; text: App.formatTime(seek.value); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85 }
                    Text { anchors.right: parent.right; text: sheet.there.buffering ? qsTr("Loading…") : App.formatTime(seek.to); color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85 }
                }
            }
            Row {
                visible: sheet.loaded
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.spacing
                component Key: IconButton {
                    property string sends
                    Accessible.name: tip
                    implicitWidth: Ui.touchMin
                    anchors.verticalCenter: parent.verticalCenter
                    onClicked: OtherDevices.send(sends)
                }
                Key { sends: "previous"; iconName: "skip-back"; tip: sheet.there.chaptered ? qsTr("Previous chapter") : qsTr("Previous") }
                Key { sends: "back"; iconName: "rotate-ccw"; tip: qsTr("Back %1 s").arg(sheet.there.back || 0) }
                Key { sends: sheet.there.focusedPlaying ? "pause" : "play"; big: true; implicitWidth: 64; iconSize: 26
                      iconName: sends; tip: sheet.there.focusedPlaying ? qsTr("Pause") : qsTr("Play") }
                Key { sends: "forward"; iconName: "rotate-cw"; tip: qsTr("Forward %1 s").arg(sheet.there.forward || 0) }
                Key { sends: "next"; iconName: "skip-forward"; tip: sheet.there.chaptered ? qsTr("Next chapter") : qsTr("Next") }
            }
            Row {
                visible: sheet.loaded
                width: parent.width
                spacing: Theme.spacing
                Icon { id: speaker; anchors.verticalCenter: parent.verticalCenter; name: "volume-2"; color: Theme.textMuted }
                Level {
                    width: parent.width - speaker.width - parent.spacing
                    label: qsTr("Volume on %1").arg(sheet.there.name || "")
                    stepSize: 0.01
                    value: Math.cbrt(sheet.there.volume || 0)   // same scale as PlayerEngine::volumeLevel
                    onMoved: (v) => OtherDevices.send("volume", v * v * v)
                }
            }
            Flow {
                visible: sheet.found
                width: parent.width
                spacing: Theme.spacing
                TButton {
                    visible: sheet.loaded && !!sheet.there.movable
                    iconName: "headphones"
                    text: qsTr("Play here instead")
                    onClicked: { OtherDevices.playHere(); sheet.close() }
                }
                TButton {
                    visible: sheet.canSend
                    iconName: "monitor-speaker"
                    text: qsTr("Send what I play here")
                    onClicked: OtherDevices.playThere()
                }
                TButton {
                    visible: sheet.loaded && !!sheet.there.other
                    iconName: "arrow-down-up"
                    text: sheet.there.music ? qsTr("Switch to the book") : qsTr("Switch to the music")
                    onClicked: OtherDevices.send("switch")
                }
            }

            Heading { visible: next.count > 0; level: 3; text: qsTr("Up next") }
            Column {
                width: parent.width
                Repeater {
                    id: next
                    model: sheet.loaded ? OtherDevices.queue.slice(OtherDevices.queueIndex + 1) : []
                    ItemDelegate {
                        id: entry
                        required property var modelData
                        required property int index
                        width: body.width
                        height: Ui.touchMin
                        onClicked: OtherDevices.jump(OtherDevices.queueIndex + 1 + index)
                        contentItem: Text {
                            verticalAlignment: Text.AlignVCenter
                            text: entry.modelData.title + (entry.modelData.author ? " · " + entry.modelData.author : "")
                            color: Theme.text
                            elide: Text.ElideRight
                        }
                        background: Rectangle { radius: Theme.radiusSmall; color: entry.down ? Theme.surfaceAlt : "transparent" }
                    }
                }
            }
        }
    }
}
