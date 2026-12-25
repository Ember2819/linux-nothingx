import QtQuick

Text {
    property bool mono: false
    property int size: 15
    property bool strong: false
    textFormat: Text.PlainText
    font.family: mono && !Skin.rtl ? Skin.mono : Skin.sans
    font.pixelSize: size
    font.weight: strong ? Font.DemiBold : Font.Normal
    font.preferShaping: true
    color: Skin.text
    renderType: Text.NativeRendering
    verticalAlignment: Text.AlignVCenter
    elide: Text.ElideRight
}
