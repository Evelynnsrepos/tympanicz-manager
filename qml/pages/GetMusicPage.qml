// GetMusicPage: Stacher-style front end for the tympanicz-fetch service: paste links, searches or
// lists, pick a format, watch the queue, answer unsure matches, follow playlists, import Spotify.
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Tympanicz

Item {
    id: page
    property int tab: 0   // 0 queue, 1 review, 2 following
    property bool editing: !Fetch.configured
    readonly property string preset: Fetch.presets.length ? Fetch.presets[presetBox.currentIndex].id : "opus"
    readonly property var stateText: ({ queued: qsTr("waiting"), working: qsTr("downloading"), review: qsTr("needs your pick"),
                                        done: qsTr("done"), skipped: qsTr("already had it"), failed: qsTr("failed"), cancelled: qsTr("cancelled") })

    Binding { target: Fetch; property: "active"; value: page.visible && Fetch.configured }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing

        // Service address and token
        GridLayout {
            visible: page.editing
            Layout.fillWidth: true
            columns: page.width > 600 ? 3 : 1
            TField { id: fUrl; Layout.fillWidth: true; text: Fetch.serverUrl; placeholderText: "http://192.168.178.60:8765" }
            TField { id: fToken; Layout.fillWidth: true; echoMode: TextInput.Password; placeholderText: qsTr("FETCH_TOKEN from the server's .env") }
            TButton { text: qsTr("Connect"); primary: true; onClicked: { Fetch.configure(fUrl.text, fToken.text); page.editing = false } }
        }
        Text {
            visible: page.editing
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Theme.textMuted
            text: qsTr("Get music uses the tympanicz-fetch service on your server (see server/README.md in the repository). Songs are downloaded there with yt-dlp and appear in your music library. Downloading from YouTube is against its terms, so keep this for personal use.")
        }

        // Add
        ColumnLayout {
            visible: Fetch.configured
            Layout.fillWidth: true
            spacing: Theme.spacing / 2
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(input.implicitHeight + 8, 120)
                TextArea {
                    id: input
                    placeholderText: qsTr("Paste a YouTube / YouTube Music link (song, playlist, channel), search for a song, or paste a list (one per line)")
                    wrapMode: TextEdit.Wrap
                    color: Theme.text
                    placeholderTextColor: Theme.textMuted
                    background: Rectangle { radius: Theme.radiusSmall; color: Theme.surfaceAlt; border.color: Theme.border }
                }
            }
            Flow {
                Layout.fillWidth: true
                spacing: Theme.spacing / 2
                TComboBox { id: presetBox; model: Fetch.presets; textRole: "label"; width: 200 }
                TField { id: plName; width: 200; placeholderText: qsTr("Playlist name (optional)") }
                TCheckBox { id: cutBox; text: qsTr("Cut non-music parts") }
                TButton {
                    text: qsTr("Download"); primary: true; enabled: input.text.trim().length > 0
                    onClicked: { Fetch.add(input.text, page.preset, plName.text, cutBox.checked); input.text = "" }
                }
                TButton {
                    text: qsTr("Follow"); enabled: input.text.trim().startsWith("http")
                    ToolTip.visible: hovered; ToolTip.text: qsTr("Check this playlist or channel every 6 hours and fetch new songs")
                    onClicked: { Fetch.subscribe(input.text, page.preset, plName.text, 6); input.text = "" }
                }
                TButton { text: qsTr("Import list…"); onClicked: listDialog.open() }
                TButton { text: qsTr("Import Spotify…"); onClicked: spotifyDialog.open() }
                TButton { iconName: "settings"; text: qsTr("Settings"); onClicked: page.editing = !page.editing }
            }
        }
        Text { visible: Fetch.error.length > 0; text: Fetch.error; color: Theme.accent; Layout.fillWidth: true; wrapMode: Text.Wrap }
        Text { visible: Fetch.message.length > 0 && Fetch.error.length === 0; text: Fetch.message; color: Theme.textMuted; Layout.fillWidth: true }

        RowLayout {
            visible: Fetch.configured
            TButton { text: qsTr("Queue"); primary: page.tab === 0; onClicked: page.tab = 0 }
            TButton { text: qsTr("Review (%1)").arg(Fetch.review.length); primary: page.tab === 1; onClicked: page.tab = 1 }
            TButton { text: qsTr("Following (%1)").arg(Fetch.subscriptions.length); primary: page.tab === 2; onClicked: page.tab = 2 }
        }

        StackLayout {
            visible: Fetch.configured
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: page.tab

            // Queue: jobs, or the songs of one job
            ListView {
                clip: true
                spacing: 4
                model: Fetch.openJobId > 0 ? Fetch.jobItems : Fetch.jobs
                ScrollBar.vertical: ScrollBar {}
                header: TButton { visible: Fetch.openJobId > 0; height: visible ? implicitHeight : 0; iconName: "arrow-left"; text: qsTr("All downloads"); onClicked: Fetch.openJobId = 0 }
                delegate: ItemDelegate {
                    id: jobRow
                    required property var modelData
                    readonly property bool isJob: Fetch.openJobId === 0
                    readonly property real frac: isJob ? (modelData.total ? modelData.done / modelData.total : 0) : modelData.progress
                    width: ListView.view.width
                    onClicked: if (isJob) Fetch.openJobId = modelData.id
                    contentItem: ColumnLayout {
                        spacing: 2
                        RowLayout {
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text
                                text: jobRow.isJob ? jobRow.modelData.label
                                                   : (jobRow.modelData.artist ? jobRow.modelData.artist + " - " : "") + (jobRow.modelData.title || jobRow.modelData.source)
                            }
                            IconButton { visible: jobRow.isJob && jobRow.modelData.open > 0; iconName: "x"; tip: qsTr("Cancel"); onClicked: Fetch.cancel(jobRow.modelData.id) }
                            IconButton { visible: jobRow.isJob && jobRow.modelData.failed > 0; iconName: "rotate-cw"; tip: qsTr("Retry failed"); onClicked: Fetch.retry(jobRow.modelData.id) }
                        }
                        ProgressBar { Layout.fillWidth: true; value: jobRow.frac; visible: jobRow.frac < 1 }
                        Text {
                            Layout.fillWidth: true; wrapMode: Text.Wrap; color: Theme.textMuted; font.pixelSize: Theme.fontSize * 0.85
                            text: jobRow.isJob
                                  ? qsTr("%1 of %2 done").arg(jobRow.modelData.done).arg(jobRow.modelData.total)
                                    + (jobRow.modelData.failed ? " · " + qsTr("%1 failed").arg(jobRow.modelData.failed) : "")
                                    + (jobRow.modelData.review ? " · " + qsTr("%1 to review").arg(jobRow.modelData.review) : "")
                                    + (jobRow.modelData.note ? " · " + jobRow.modelData.note : "")
                                  : (page.stateText[jobRow.modelData.state] || jobRow.modelData.state) + (jobRow.modelData.error ? ": " + jobRow.modelData.error : "")
                        }
                    }
                    background: Rectangle { radius: Theme.radiusSmall; color: jobRow.hovered ? Theme.surfaceAlt : Theme.surface; border.color: Theme.border }
                }
            }

            // Review: searches without a confident match
            ListView {
                clip: true
                spacing: Theme.spacing
                model: Fetch.review
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: rev
                    required property var modelData
                    width: ListView.view.width
                    height: revCol.implicitHeight + Theme.spacing * 2
                    radius: Theme.radiusSmall
                    color: Theme.surface
                    border.color: Theme.border
                    ColumnLayout {
                        id: revCol
                        anchors { fill: parent; margins: Theme.spacing }
                        RowLayout {
                            Text { Layout.fillWidth: true; font.bold: true; color: Theme.text; elide: Text.ElideRight; text: (rev.modelData.artist ? rev.modelData.artist + " - " : "") + rev.modelData.title }
                            TButton { text: qsTr("Skip"); onClicked: Fetch.skip(rev.modelData.id) }
                        }
                        Repeater {
                            model: rev.modelData.candidates
                            RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Text {
                                    Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.textMuted
                                    text: modelData.title + " · " + (modelData.channel || "") + " · " + App.formatTime(modelData.duration || 0)
                                }
                                TButton { text: qsTr("Use this"); onClicked: Fetch.choose(rev.modelData.id, modelData.id) }
                            }
                        }
                        Text { visible: rev.modelData.candidates.length === 0; text: qsTr("Nothing found on YouTube"); color: Theme.textMuted }
                    }
                }
                Text { anchors.centerIn: parent; visible: Fetch.review.length === 0; text: qsTr("Nothing to review"); color: Theme.textMuted }
            }

            // Following: playlists/channels fetched on a schedule
            ListView {
                clip: true
                model: Fetch.subscriptions
                delegate: ItemDelegate {
                    required property var modelData
                    width: ListView.view.width
                    contentItem: RowLayout {
                        Text { Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.text; text: (modelData.playlist ? modelData.playlist + " · " : "") + modelData.url }
                        Text { text: qsTr("every %1 h").arg(modelData.interval_hours); color: Theme.textMuted }
                        IconButton { iconName: "x"; tip: qsTr("Stop following"); onClicked: Fetch.unsubscribe(modelData.id) }
                    }
                }
                Text { anchors.centerIn: parent; visible: Fetch.subscriptions.length === 0; width: parent.width; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter; color: Theme.textMuted
                       text: qsTr("Paste a playlist or channel link above and press Follow to keep it updated") }
            }
        }
    }

    FileDialog {
        id: listDialog
        title: qsTr("Playlist list (.txt or .csv)")
        nameFilters: [qsTr("Lists (*.txt *.csv)"), qsTr("All files (*)")]
        onAccepted: Fetch.importListFile(selectedFile, page.preset, plName.text)
    }
    FileDialog {
        id: spotifyDialog
        title: qsTr("spotify-export.json from the Spotify export script")
        nameFilters: [qsTr("Spotify export (*.json)")]
        onAccepted: Fetch.importSpotifyFile(selectedFile, page.preset)
    }
}
