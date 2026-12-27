// LikeButton: the heart of a music server song, filled when it is liked (starred there). Hidden for anything else.
import QtQuick
import Tympanicz

IconButton {
    property string itemId
    // likedCount is read so this updates with every change.
    readonly property bool liked: Navidrome.likedCount >= 0 && Navidrome.isLiked(itemId)
    visible: itemId.startsWith("nd:")
    iconName: "heart"
    filled: liked
    active: liked
    tip: liked ? qsTr("Remove from liked songs") : qsTr("Like")
    Accessible.name: tip
    onClicked: Navidrome.setLiked(itemId, !liked)
}
