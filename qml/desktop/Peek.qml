// Peek: the taskbar's hover popout (docs/UI-PLAN.md §2): a small frosted card that grows out of the
// taskbar edge beside the hovered entry. Downloads shows the active download and its progress,
// Music the three newest albums, Library what Speech is playing. A click on the entry still
// navigates; the peek only looks. Off when the theme turns peeks off.
import QtQuick
import Tympanicz

Grow {
    id: peek
    property string kind: ""            // "downloads", "music", "library" or "" (hidden)
    property real anchorY: 0            // centre of the hovered entry, in the peek's parent
    property bool hovered: hover.hovered
    from: App.taskbarRight ? "right" : "left"
    shown: kind.length > 0 && Theme.peeks
    width: 260
    height: box.implicitHeight + Theme.spacing * 2.4
    y: Math.max(Theme.spacing, Math.min(parent.height - height - Theme.spacing, anchorY - height / 2))
    z: 50

    HoverHandler { id: hover }

    Rectangle {
        id: frame
        width: peek.width
        height: peek.height
        radius: Theme.radius
        color: Theme.background   // opaque, so the page never shows through
        border.color: Theme.border
        Rectangle { anchors.fill: parent; radius: parent.radius; color: Theme.surface }

        Column {
            id: box
            x: Theme.spacing * 1.2
            y: Theme.spacing * 1.2
            width: parent.width - Theme.spacing * 2.4
            spacing: Theme.spacing * 0.6

            // Downloads: the active one, its progress, how many wait.
            Column {
                visible: peek.kind === "downloads"
                width: parent.width
                spacing: Theme.spacing * 0.4
                Heading { level: 3; text: Downloads.queue.length ? qsTr("Downloading") : qsTr("Downloads") }
                Text {
                    width: parent.width
                    text: Downloads.queue.length ? Downloads.queue[0].title : qsTr("%1 on this device").arg(Downloads.downloads.length)
                    color: Theme.text
                    elide: Text.ElideRight
                }
                Rectangle {
                    visible: Downloads.queue.length > 0
                    width: parent.width; height: 4; radius: 2
                    color: Theme.border
                    Rectangle { width: parent.width * Downloads.activeProgress; height: parent.height; radius: 2; color: Theme.accent }
                }
                Text {
                    visible: Downloads.queue.length > 1
                    text: qsTr("%1 more waiting").arg(Downloads.queue.length - 1)
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSize * 0.85
                }
            }

            // Music: the three newest albums.
            Column {
                visible: peek.kind === "music"
                width: parent.width
                spacing: Theme.spacing * 0.4
                Heading { level: 3; text: Navidrome.signedIn ? qsTr("New albums") : qsTr("Music") }
                Text { visible: !Navidrome.signedIn; text: qsTr("Connect your music server in Settings"); color: Theme.textMuted; wrapMode: Text.Wrap; width: parent.width }
                Row {
                    spacing: Theme.spacing * 0.6
                    Repeater {
                        model: Navidrome.signedIn ? Navidrome.albums.slice(0, 3) : []
                        Cover {
                            required property var modelData
                            width: (box.width - Theme.spacing * 1.2) / 3
                            height: width
                            source: modelData.cover || ""
                            fallbackText: modelData.title
                        }
                    }
                }
            }

            // Library: what Speech is playing.
            Column {
                visible: peek.kind === "library"
                width: parent.width
                spacing: Theme.spacing * 0.4
                Heading { level: 3; text: Mixer.speech.loaded ? qsTr("Listening to") : qsTr("Library") }
                Text {
                    width: parent.width
                    text: Mixer.speech.loaded ? Mixer.speech.title + (Mixer.speech.chapterTitle ? " · " + Mixer.speech.chapterTitle : "") : qsTr("Nothing playing")
                    color: Mixer.speech.loaded ? Theme.text : Theme.textMuted
                    elide: Text.ElideRight
                }
            }
        }
    }
}
