// TComboBox: themed dropdown: frosted field like TField, a Lucide chevron, and a themed popup list.
import QtQuick
import QtQuick.Controls

ComboBox {
    id: control
    hoverEnabled: true
    implicitHeight: 44
    leftPadding: Theme.spacing * 1.4
    rightPadding: Theme.spacing * 3.6
    contentItem: Text {
        text: control.displayText
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Icon {
        x: control.width - width - Theme.spacing * 1.2
        anchors.verticalCenter: parent.verticalCenter
        name: "chevron-down"
        size: 16
        color: control.hovered || control.popup.visible ? Theme.accent : Theme.textMuted
    }
    background: Rectangle {
        radius: Theme.radiusSmall
        color: Theme.surface
        border.color: control.popup.visible || control.activeFocus ? Theme.accent : Theme.border
    }
    delegate: ItemDelegate {
        id: row
        required property int index
        required property var modelData
        width: control.width
        highlighted: control.highlightedIndex === index
        contentItem: Text {
            text: control.textRole ? row.modelData[control.textRole] : row.modelData
            color: control.currentIndex === row.index ? Theme.accent : Theme.text
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: row.highlighted ? Theme.surfaceAlt : "transparent"
        }
    }
    popup: Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + padding * 2, 360)
        padding: 4
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
        }
        background: Rectangle { radius: Theme.radiusSmall; color: Theme.background; border.color: Theme.border }
    }
}
