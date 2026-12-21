// SpotifyPage: Music › Spotify: search, liked songs and playlists from your Spotify account, and a
// remote bar for what Spotify is playing (play/pause, skip, seek, choose device). Audio stays in Spotify.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    property bool showingSongs: false
    property bool pickingDevice: false

    // Poll Spotify's playback state only while this tab is on screen.
    Binding { target: Spotify; property: "watching"; value: page.visible && Spotify.signedIn }
    onVisibleChanged: if (visible && Spotify.signedIn && Spotify.playlists.length === 0) Spotify.loadPlaylists()

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        SpotifyConnect { visible: !Spotify.signedIn; Layout.fillWidth: true }

        RowLayout {
            visible: Spotify.signedIn
            Layout.fillWidth: true
            TField { id: query; Layout.fillWidth: true; placeholderText: qsTr("Search Spotify"); onAccepted: go.clicked() }
            TButton { id: go; text: qsTr("Search"); primary: true; enabled: query.text.length > 0; onClicked: { Spotify.search(query.text); page.showingSongs = true } }
        }
        Flow {
            visible: Spotify.signedIn
            Layout.fillWidth: true
            spacing: Theme.spacing * 0.5
            Chip { text: qsTr("Playlists"); on: !page.showingSongs; onClicked: { page.showingSongs = false; Spotify.loadPlaylists() } }
            Chip { text: qsTr("Liked songs"); iconName: "bookmark"; onClicked: { Spotify.openLiked(); page.showingSongs = true } }
            Chip { visible: page.showingSongs; on: true; text: Spotify.songsTitle; onClicked: page.showingSongs = true }
        }
        Text { visible: Spotify.signedIn && Spotify.error.length > 0; Layout.fillWidth: true; text: Spotify.error; color: Theme.textMuted; wrapMode: Text.Wrap }
        BusyIndicator { visible: Spotify.busy && !Spotify.watching; running: visible; Layout.alignment: Qt.AlignHCenter }

        // ---- playlists ----
        ListView {
            visible: Spotify.signedIn && !page.showingSongs
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            model: Spotify.playlists
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                id: pl
                required property var modelData
                width: ListView.view.width
                onClicked: { Spotify.openPlaylist(pl.modelData.id, pl.modelData.title); page.showingSongs = true }
                contentItem: RowLayout {
                    spacing: Theme.spacing
                    Cover { Layout.preferredWidth: 44; Layout.preferredHeight: 44; source: pl.modelData.cover; fallbackText: pl.modelData.title }
                    Text { Layout.fillWidth: true; text: pl.modelData.title; color: Theme.text; elide: Text.ElideRight }
                    Text { text: qsTr("%n song(s)", "", pl.modelData.songCount); color: Theme.textMuted }
                }
                background: Rectangle { radius: Theme.radiusSmall; color: pl.hovered ? Theme.surfaceAlt : "transparent" }
            }
        }

        // ---- songs (playlist, liked or search) ----
        ListView {
            visible: Spotify.signedIn && page.showingSongs
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 2
            model: Spotify.songs
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                id: song
                required property var modelData
                required property int index
                width: ListView.view.width
                readonly property bool current: Spotify.nowPlaying.uri === song.modelData.uri
                onClicked: Spotify.playSong(index)
                contentItem: RowLayout {
                    spacing: Theme.spacing
                    Cover { Layout.preferredWidth: 40; Layout.preferredHeight: 40; source: song.modelData.cover; fallbackText: song.modelData.title }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.fillWidth: true; text: song.modelData.title; color: song.current ? Theme.accent : Theme.text; elide: Text.ElideRight }
                        Text { Layout.fillWidth: true; text: song.modelData.author + " · " + App.formatTime(song.modelData.duration); color: Theme.textMuted; elide: Text.ElideRight }
                    }
                }
                background: Rectangle { radius: Theme.radiusSmall; color: song.hovered ? Theme.surfaceAlt : "transparent" }
            }
        }

        // ---- Spotify Connect remote ----
        Flow {
            visible: page.pickingDevice && Spotify.signedIn
            Layout.fillWidth: true
            spacing: Theme.spacing * 0.5
            Repeater {
                model: Spotify.devices
                Chip {
                    required property var modelData
                    text: modelData.name
                    on: modelData.active
                    onClicked: { Spotify.useDevice(modelData.id); page.pickingDevice = false }
                }
            }
            Text { visible: Spotify.devices.length === 0; text: qsTr("No Spotify devices. Open Spotify on a phone, computer or speaker."); color: Theme.textMuted; wrapMode: Text.Wrap; width: parent.width }
        }
        Rectangle {
            visible: Spotify.signedIn
            Layout.fillWidth: true
            implicitHeight: bar.implicitHeight + Theme.spacing * 1.2
            radius: Theme.radius
            color: Theme.surface
            border.color: Theme.border
            ColumnLayout {
                id: bar
                anchors.fill: parent
                anchors.margins: Theme.spacing * 0.6
                spacing: 0
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacing
                    Cover { Layout.preferredWidth: 44; Layout.preferredHeight: 44; source: Spotify.nowPlaying.cover || ""; fallbackText: Spotify.nowPlaying.title || "♪" }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.fillWidth: true; text: Spotify.nowPlaying.title || qsTr("Nothing playing on Spotify"); color: Theme.text; elide: Text.ElideRight }
                        Text {
                            Layout.fillWidth: true
                            visible: !!Spotify.nowPlaying.title
                            text: (Spotify.nowPlaying.author || "") + " · " + qsTr("on %1").arg(Spotify.nowPlaying.device || "")
                            color: Theme.textMuted; elide: Text.ElideRight
                        }
                    }
                    IconButton { iconName: "skip-back"; tip: qsTr("Previous"); onClicked: Spotify.previous() }
                    IconButton { iconName: Spotify.nowPlaying.playing ? "pause" : "play"; big: true; tip: Spotify.nowPlaying.playing ? qsTr("Pause") : qsTr("Play"); onClicked: Spotify.togglePlay() }
                    IconButton { iconName: "skip-forward"; tip: qsTr("Next"); onClicked: Spotify.next() }
                    IconButton { iconName: "radio"; tip: qsTr("Play on…"); toggle: true; active: page.pickingDevice; onClicked: { page.pickingDevice = !page.pickingDevice; if (page.pickingDevice) Spotify.loadDevices() } }
                }
                Seekbar {
                    visible: !!Spotify.nowPlaying.title
                    Layout.fillWidth: true
                    from: 0
                    to: Math.max(1, Spotify.nowPlaying.duration || 1)
                    value: Spotify.nowPlaying.position || 0
                    onMoved: Spotify.seek(value)
                }
            }
        }
    }
}
