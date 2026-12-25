import QtQuick
import QtQuick.Controls

AbstractButton {
    id: control
    property string symbol
    property string hint
    property bool selected: false
    property bool flat: false
    property bool compact: false
    property bool stacked: false
    property color ink: selected ? Skin.accentInk : Skin.text
    property int iconSize: stacked ? 26 : 19
    implicitHeight: stacked ? 84 : compact ? 35 : 44
    implicitWidth: Math.max(implicitHeight, label.implicitWidth + (symbol ? iconSize + 10 : 0) + 26)
    hoverEnabled: true
    opacity: enabled ? 1 : 0.47
    focusPolicy: Qt.StrongFocus
    Accessible.name: text || hint
    ToolTip.visible: hovered && hint.length > 0
    ToolTip.text: hint
    ToolTip.delay: 450
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: Rectangle {
        radius: Math.min(theme.radius, 8)
        color: control.selected ? Skin.accent : control.hovered ? Skin.hover : control.flat ? "transparent" : Skin.surface
        border.width: control.visualFocus ? 2 : 0
        border.color: Skin.text
        opacity: control.down ? 0.72 : 1
        Behavior on color { ColorAnimation { duration: 100 } }
    }
    contentItem: Item {
        Glyph {
            id: image
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: control.stacked ? -13 : 0
            anchors.horizontalCenterOffset: control.stacked || !label.visible ? 0 : (Skin.rtl ? 1 : -1) * (label.width + 9) / 2
            symbol: control.symbol
            ink: control.ink
            width: control.iconSize
            height: width
            visible: !!symbol
        }
        Ink {
            id: label
            anchors.centerIn: parent
            anchors.verticalCenterOffset: control.stacked ? 16 : 0
            anchors.horizontalCenterOffset: control.stacked || !image.visible ? 0 : (Skin.rtl ? -1 : 1) * (image.width + 9) / 2
            visible: !!control.text
            width: Math.max(1, Math.min(implicitWidth, parent.width - (control.stacked || !image.visible ? 12 : image.width + 20)))
            text: control.text
            strong: true
            size: control.compact || control.stacked ? 14 : 15
            minimumPixelSize: 11
            fontSizeMode: Text.HorizontalFit
            color: control.ink
        }
    }
}
