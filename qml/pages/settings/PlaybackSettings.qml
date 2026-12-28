// PlaybackSettings: Settings › Playback: skip amounts, sleep fade, crossfade, gapless, loudness, the two channels
// (listening mode, ducking: the defaults the Mixer changes for the moment), audio cleanup, and downloads and buffering.
// Everything applies to both channels' engines.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: sec
    spacing: Theme.spacing
    function both(set) { set(Mixer.speech); set(Mixer.music) }

    SettingRow {
        label: qsTr("Skip back (seconds)")
        TSpinBox { from: 1; to: 600; value: Player.skipBackSeconds; editable: true; onValueModified: sec.both(p => p.skipBackSeconds = value) }
    }
    SettingRow {
        label: qsTr("Skip forward (seconds)")
        TSpinBox { from: 1; to: 600; value: Player.skipForwardSeconds; editable: true; onValueModified: sec.both(p => p.skipForwardSeconds = value) }
    }
    SettingRow {
        label: qsTr("Sleep timer fade (seconds)")
        TSpinBox { from: 0; to: 60; value: Player.sleep.fadeSeconds; editable: true; onValueModified: sec.both(p => p.sleep.fadeSeconds = value) }
    }
    SettingRow {
        label: qsTr("Crossfade between songs (seconds, 0 = off)")
        TSpinBox { from: 0; to: 12; value: Mixer.music.songCrossfade; editable: true; onValueModified: Mixer.music.songCrossfade = value }
    }
    TCheckBox {
        text: qsTr("No gap between songs (when crossfade is off)")
        checked: Mixer.music.gapless
        onToggled: Mixer.music.gapless = checked
    }
    TCheckBox {
        text: qsTr("Play songs equally loud, by the loudness tags in their files")
        checked: Mixer.music.evenLoudness
        onToggled: Mixer.music.evenLoudness = checked
    }

    TCheckBox {
        text: qsTr("When the music queue ends, go on with similar songs from your library")
        checked: Autoplay.on
        onToggled: Autoplay.on = checked
    }

    Heading { level: 2; text: qsTr("Two channels"); Layout.topMargin: Theme.spacing * 2 }
    SettingRow {
        label: qsTr("Starting the other channel")
        Chip { text: qsTr("Pauses this one"); on: Mixer.mode === "one"; onClicked: Mixer.mode = "one" }
        Chip { text: qsTr("Plays both together"); on: Mixer.mode === "both"; onClicked: Mixer.mode = "both" }
    }
    TCheckBox {
        text: qsTr("Lower music while an audiobook, podcast or read-aloud is speaking")
        checked: Mixer.duck
        onToggled: Mixer.duck = checked
    }
    SettingRow {
        visible: Mixer.duck
        label: qsTr("Music volume while speech plays (%)")
        TSpinBox { from: 0; to: 100; stepSize: 5; value: Math.round(Mixer.duckLevel * 100); editable: true; onValueModified: Mixer.duckLevel = value / 100 }
    }

    Heading { level: 2; text: qsTr("Audio cleanup"); Layout.topMargin: Theme.spacing * 2 }
    Repeater {
        model: [
            ["pitchCorrection", qsTr("Keep voices natural when changing speed (no chipmunk effect)")],
            ["voice", qsTr("Clearer voice: cut rumble and boxiness, lift speech")],
            ["leveler", qsTr("Even out volume: quiet and loud narrators sound alike")],
            ["denoise", qsTr("Reduce hum and hiss between words")],
            ["skipSilence", qsTr("Speed through long silences")]
        ]
        TCheckBox {
            required property var modelData
            visible: modelData[0] !== "pitchCorrection" || Player.cleanup.pitchCorrectionAvailable
            text: modelData[1]
            checked: Player.cleanup[modelData[0]]
            onToggled: sec.both(p => p.cleanup[modelData[0]] = checked)
        }
    }

    Heading { level: 2; text: qsTr("Downloads"); Layout.topMargin: Theme.spacing * 2 }
    SettingRow {
        label: qsTr("Storage limit (MB, 0 = none)")
        TSpinBox { from: 0; to: 1000000; stepSize: 1024; value: Downloads.storageLimitMb; editable: true; onValueModified: Downloads.storageLimitMb = value }
    }
    SettingRow {
        label: qsTr("Download ahead while listening")
        Repeater {
            model: [[0, qsTr("Off")], [60, qsTr("1 hour")], [180, qsTr("3 hours")], [480, qsTr("8 hours")]]
            Chip { required property var modelData; text: modelData[1]; on: Downloads.keepAheadMinutes === modelData[0]; onClicked: Downloads.keepAheadMinutes = modelData[0] }
        }
    }
    SettingRow {
        label: qsTr("Buffer when streaming (minutes)")
        TSpinBox { from: 1; to: 240; stepSize: 5; value: Media.bufferMinutes; editable: true; onValueModified: Media.bufferMinutes = value }
    }
    TCheckBox {
        text: qsTr("Delete audiobooks and podcasts when finished")
        checked: Downloads.autoDeleteFinished
        onToggled: Downloads.autoDeleteFinished = checked
    }
}
