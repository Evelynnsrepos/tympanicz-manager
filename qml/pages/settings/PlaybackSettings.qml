// PlaybackSettings: Settings › Playback: skip amounts, sleep fade, crossfade, the two channels
// (listening mode, ducking: the defaults the Mixer changes for the moment), and audio cleanup.
// Everything applies to both channels' engines.
import QtQuick
import QtQuick.Layouts
import Tympanicz

ColumnLayout {
    id: sec
    spacing: Theme.spacing
    component Label2: Text { color: Theme.textMuted; Layout.preferredWidth: 220 }
    function both(set) { set(Mixer.speech); set(Mixer.music) }

    RowLayout {
        Label2 { text: qsTr("Skip back (seconds)") }
        TSpinBox { from: 1; to: 600; value: Player.skipBackSeconds; editable: true; onValueModified: sec.both(p => p.skipBackSeconds = value) }
    }
    RowLayout {
        Label2 { text: qsTr("Skip forward (seconds)") }
        TSpinBox { from: 1; to: 600; value: Player.skipForwardSeconds; editable: true; onValueModified: sec.both(p => p.skipForwardSeconds = value) }
    }
    RowLayout {
        Label2 { text: qsTr("Sleep timer fade (seconds)") }
        TSpinBox { from: 0; to: 60; value: Player.sleep.fadeSeconds; editable: true; onValueModified: sec.both(p => p.sleep.fadeSeconds = value) }
    }
    RowLayout {
        Label2 { text: qsTr("Crossfade between songs (seconds, 0 = off)") }
        TSpinBox { from: 0; to: 12; value: Mixer.music.songCrossfade; editable: true; onValueModified: Mixer.music.songCrossfade = value }
    }

    Heading { level: 2; text: qsTr("Two channels"); Layout.topMargin: Theme.spacing * 2 }
    RowLayout {
        Label2 { text: qsTr("Starting the other channel") }
        Chip { text: qsTr("Pauses this one"); on: Mixer.mode === "one"; onClicked: Mixer.mode = "one" }
        Chip { text: qsTr("Plays both together"); on: Mixer.mode === "both"; onClicked: Mixer.mode = "both" }
    }
    TCheckBox {
        text: qsTr("Lower music while an audiobook, podcast or read-aloud is speaking")
        checked: Mixer.duck
        onToggled: Mixer.duck = checked
    }
    RowLayout {
        visible: Mixer.duck
        Label2 { text: qsTr("Music volume while speech plays (%)") }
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
    RowLayout {
        Label2 { text: qsTr("Storage limit (MB, 0 = none)") }
        TSpinBox { from: 0; to: 1000000; stepSize: 1024; value: Downloads.storageLimitMb; editable: true; onValueModified: Downloads.storageLimitMb = value }
    }
    TCheckBox {
        text: qsTr("Delete downloads when finished")
        checked: Downloads.autoDeleteFinished
        onToggled: Downloads.autoDeleteFinished = checked
    }
}
