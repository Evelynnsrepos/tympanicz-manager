// CodeScanner: the camera picture with a frame to aim at; codes found in it go to Transfer. Only loaded where the app
// can scan (Android), because desktop packages come without the QtMultimedia QML module.
import QtQuick
import QtMultimedia
import Tympanicz

Item {
    implicitHeight: width
    clip: true
    CaptureSession {
        camera: Camera { active: true; focusMode: Camera.FocusModeAuto }
        videoOutput: picture
    }
    VideoOutput {
        id: picture
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectCrop
        Component.onCompleted: Transfer.watch(videoSink)
    }
    Rectangle {
        anchors.centerIn: parent
        width: parent.width * 0.7
        height: width
        radius: Theme.radius
        color: "transparent"
        border { width: 3; color: Theme.accent }
    }
}
