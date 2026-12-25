import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AbstractButton {
    id: row
    property string symbol
    property string value
    property string field
    property bool immediate: true
    property bool checkedValue: !!field && backend.values[field] === 1
    property bool known: !field || backend.values[field] !== undefined
    enabled: known && !backend.busy && !backend.ringing && !backend.fitting
    implicitHeight: 55
    hoverEnabled: true
    Accessible.name: text
    Accessible.description: field && known ? (checkedValue ? qsTr("On") : qsTr("Off")) : value
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    onClicked: if (field && immediate) backend.set(field, checkedValue ? 0 : 1)
    background: Rectangle {
        color: row.hovered || row.visualFocus ? Skin.surface : "transparent"
        radius: theme.radius
        border.width: row.visualFocus ? 1 : 0
        border.color: Skin.accent
    }
    contentItem: RowLayout {
        spacing: 12
        Glyph {
            visible: !!row.symbol
            symbol: row.symbol
            ink: Skin.faint
        }
        Ink {
            text: row.text
            Layout.fillWidth: true
            size: 16
            wrapMode: Text.Wrap
            elide: Text.ElideNone
        }
        Ink {
            visible: !row.known || !!row.value
            text: row.known ? row.value : qsTr("Unavailable")
            color: Skin.faint
            Layout.maximumWidth: row.width * 0.53
            horizontalAlignment: Text.AlignRight
            wrapMode: Text.Wrap
            elide: Text.ElideNone
        }
        Glyph {
            visible: !row.field && row.known
            symbol: "next"
            rotation: Skin.rtl ? 180 : 0
            ink: Skin.faint
            implicitWidth: 16
            implicitHeight: 16
        }
        Rectangle {
            visible: !!row.field && row.known
            implicitWidth: 42
            implicitHeight: 23
            radius: height / 2
            color: row.checkedValue ? Skin.accent : Skin.mix(Skin.paper, Skin.text, 0.27)
            Behavior on color { ColorAnimation { duration: 130 } }
            Rectangle {
                y: 4
                x: row.checkedValue !== Skin.rtl ? 23 : 4
                width: 15
                height: 15
                radius: width / 2
                color: row.checkedValue ? Skin.accentInk : Skin.paper
                Behavior on x { NumberAnimation { duration: 130; easing.type: Easing.OutCubic } }
            }
        }
    }
}
