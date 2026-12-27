// KeepOfflineButton: keeps an album, playlist, the liked songs or a mix on this device (OfflineMusic): its
// songs download, and later changes follow. Pressing it again lets go of them.
import QtQuick
import Tympanicz

TButton {
    property string kind      // album, playlist, liked, mix
    property string listId
    property string title
    readonly property bool kept: Offline.lists.some(l => l.kind === kind && l.id === listId)
    iconName: kept ? "check" : "download"
    text: kept ? qsTr("Kept offline") : qsTr("Keep offline")
    onClicked: {
        if (kept) Offline.drop(kind, listId)
        else { Offline.keep(kind, listId, title); Nav.toast(qsTr("New songs in %1 will download by themselves").arg(title)) }
    }
}
