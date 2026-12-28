// VolumeLevel: the volume Level of one channel, in 1 % steps on the player's `volumeLevel` scale (most
// of it is quiet). Music that is ducked under speech is drawn lighter above its lowered level.
import QtQuick
import Tympanicz

Level {
    required property var player
    label: qsTr("Volume")
    stepSize: 0.01
    value: player.volumeLevel
    lightFrom: player === Mixer.music && Mixer.ducking ? value * Math.cbrt(Mixer.duckLevel) : -1
    onMoved: (v) => player.volumeLevel = v
}
