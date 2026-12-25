import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtCore

Rectangle {
    id: stage
    property bool online
    property bool compact: false
    property int selectedSide: 0
    property bool manualCase: false
    readonly property bool showCase: selectedSide === 4 || (selectedSide === 0 && manualCase)
    readonly property int margin: compact ? 20 : Math.max(20, Math.min(44, width * 0.092))
    // Swatch positions are saved locally. Append new finishes to keep existing selections.
    readonly property var finishes: [
        { name: qsTr("Orange"), color: "#ff612b", base: "qrc:/buds/orange_" },
        { name: qsTr("Dark grey"), color: "#46474b", base: "qrc:/buds/black_" },
        { name: qsTr("Light grey"), color: "#dedfe2", base: "qrc:/buds/white_" },
        { name: qsTr("Blue"), color: "#455978", base: "qrc:/buds/blue_" },
        { name: qsTr("Green"), color: "#289773", base: "image://finish/green/" },
        { name: qsTr("Black"), color: "#090909", base: "image://finish/black/", outline: 0.40, glow: 0.18 }
    ]
    readonly property var finish: finishes[paint.finish] ?? finishes[0]
    color: Skin.stage
    clip: true

    Settings {
        id: paint
        category: "Artwork"
        property int finish: 0
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: stage.margin
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Ink {
                Layout.fillWidth: true
                text: "CMF Buds Pro 2"
                size: stage.compact ? 26 : Math.min(36, Math.round(stage.width / 12))
                minimumPixelSize: 19
                fontSizeMode: Text.HorizontalFit
                font.letterSpacing: -1.1
                strong: true
            }
            Pad {
                objectName: "toggleCase"
                focusPolicy: Qt.TabFocus
                visible: !stage.selectedSide
                compact: true
                implicitWidth: 35
                symbol: stage.manualCase ? "buds" : "case"
                hint: stage.manualCase ? qsTr("Show earbuds") : qsTr("Show case")
                onClicked: stage.manualCase = !stage.manualCase
            }
        }
        Item { implicitHeight: 10 }
        RowLayout {
            spacing: stage.width < 360 ? 3 : 5
            Repeater {
                model: stage.finishes
                delegate: AbstractButton {
                    id: swatch
                    required property int index
                    required property var modelData
                    objectName: "color" + index
                    focusPolicy: Qt.TabFocus
                    implicitWidth: 24
                    implicitHeight: 24
                    Accessible.name: modelData.name
                    ToolTip.text: modelData.name
                    ToolTip.delay: 450
                    ToolTip.visible: hovered
                    hoverEnabled: true
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    onClicked: paint.finish = index
                    background: Rectangle {
                        color: "transparent"
                        radius: width / 2
                        border.color: swatch.visualFocus ? Skin.accent : Skin.text
                        border.width: swatch.index === paint.finish || swatch.visualFocus ? 1 : 0
                        Rectangle {
                            anchors.centerIn: parent
                            width: swatch.hovered ? 19 : 16
                            height: width
                            radius: width / 2
                            color: swatch.modelData.color
                            border.color: Qt.alpha(Skin.text, swatch.modelData.outline ?? 0.17)
                        }
                    }
                }
            }
            Ink {
                objectName: "finishName"
                Layout.leftMargin: 8
                Layout.fillWidth: true
                mono: true
                size: 12
                color: Skin.faint
                text: stage.finish.name.toUpperCase()
                font.letterSpacing: 1.25
            }
        }
        Item {
            id: visual
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 14
            Layout.bottomMargin: 16
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            readonly property real scaleUnit: Math.min(width / 340, height / 310, 1.8)
            Canvas {
                objectName: "backdrop"
                width: stage.width
                height: parent.height
                anchors.centerIn: parent
                property color ink: Skin.text
                readonly property real glow: theme.light ? 0.105 : (stage.finish.glow ?? 0.105)
                onInkChanged: requestPaint()
                onGlowChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const dx = width / 2, dy = height / 2
                    const light = ctx.createRadialGradient(dx, dy, 0, dx, dy, Math.min(dx,dy)*1.13)
                    light.addColorStop(0, Qt.alpha(ink, glow))
                    light.addColorStop(1, Qt.alpha(ink, 0))
                    ctx.fillStyle = light
                    ctx.fillRect(0,0,width,height)
                    ctx.fillStyle = ink
                    ctx.globalAlpha = 0.17
                    for (let y = Math.floor(dy)%14; y < height; y += 14) {
                        for (let x = Math.floor(dx)%14; x < width; x += 14) {
                            ctx.beginPath()
                            ctx.arc(x,y,0.83,0,2*Math.PI)
                            ctx.fill()
                        }
                    }
                    // Fade the glow and dots together before the canvas ends.
                    // The product and battery labels are outside this mask.
                    const edge = Math.min(0.24, 84 / height)
                    const fade = ctx.createLinearGradient(0, 0, 0, height)
                    fade.addColorStop(0, "transparent")
                    fade.addColorStop(edge, "white")
                    fade.addColorStop(1 - edge, "white")
                    fade.addColorStop(1, "transparent")
                    ctx.globalAlpha = 1
                    ctx.globalCompositeOperation = "destination-in"
                    ctx.fillStyle = fade
                    ctx.fillRect(0, 0, width, height)
                }
            }
            Repeater {
                model: 4
                delegate: Item {
                    required property int index
                    x: index%2 === 0 ? 0 : visual.width
                    y: index < 2 ? 18 : visual.height - 18
                    opacity: 0.45
                    Rectangle { x: -4; width: 9; height: 1; color: Skin.faint }
                    Rectangle { y: -4; width: 1; height: 9; color: Skin.faint }
                }
            }
            Repeater {
                model: 2
                delegate: Image {
                    required property int index
                    objectName: "earbud" + index
                    width: 250 * visual.scaleUnit
                    height: width
                    source: stage.finish.base + (index ? "right.png" : "left.png")
                    anchors.centerIn: parent
                    anchors.horizontalCenterOffset: (index ? 80 : -80) * visual.scaleUnit
                    anchors.verticalCenterOffset: (index ? 34 : -34) * visual.scaleUnit
                    rotation: index ? -24 : 24
                    mipmap: true
                    opacity: stage.showCase ? 0 : stage.selectedSide && stage.selectedSide !== index+2 ? 0.34 : 1
                    scale: stage.showCase ? 0.88 : stage.selectedSide === index+2 ? 1.1 : 1
                    Behavior on scale { NumberAnimation { duration: 230; easing.type: Easing.OutCubic } }
                    Behavior on opacity { NumberAnimation { duration: 155 } }
                }
            }
            Image {
                objectName: "caseArtwork"
                anchors.centerIn: parent
                width: 340 * visual.scaleUnit
                height: width
                rotation: -12
                source: stage.finish.base + "case.png"
                mipmap: true
                opacity: stage.showCase ? 1 : 0
                scale: stage.showCase ? 1 : 0.89
                Behavior on scale { NumberAnimation { duration: 230; easing.type: Easing.OutCubic } }
                Behavior on opacity { NumberAnimation { duration: 155 } }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: stage.width > 400 ? 24 : 12
            visible: stage.online
            Repeater {
                model: [qsTr("Left"), qsTr("Right"), qsTr("Case")]
                delegate: ColumnLayout {
                    id: cell
                    required property int index
                    required property string modelData
                    readonly property int level: backend.values["battery" + (index + 2)] ?? -1
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    spacing: 6
                    RowLayout {
                        spacing: 3
                        Ink {
                            text: cell.modelData.toUpperCase()
                            color: Skin.faint
                            size: 12
                            mono: true
                            font.letterSpacing: 1.1
                        }
                        Glyph {
                            visible: !!backend.values["charging" + (cell.index + 2)]
                            symbol: "charge"
                            ink: Skin.accent
                            implicitWidth: 15
                            implicitHeight: 15
                        }
                    }
                    Ink {
                        objectName: "battery" + cell.index
                        text: cell.level < 0 ? "—" : qsTr("%1%").arg(Skin.number(cell.level,0))
                        size: stage.compact ? 21 : Math.min(29, Math.round(stage.width / 16))
                        mono: true
                        font.letterSpacing: -1.1
                    }
                    Row {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        spacing: 2
                        Repeater {
                            model: 10
                            delegate: Rectangle {
                                required property int index
                                height: 5
                                width: (parent.width - 18) / 10
                                color: cell.level > index * 10 ? (cell.level <= 20 ? theme.colors.red : Skin.accent) : Skin.line
                            }
                        }
                    }
                }
            }
        }
        RowLayout {
            visible: !stage.online
            Layout.fillWidth: true
            Ink {
                mono: true
                size: 12
                font.letterSpacing: 1
                text: "CMF BY NOTHING"
                color: Skin.faint
            }
            Item { Layout.fillWidth: true }
            Ink { mono: true; size: 12; text: "B172"; color: Skin.faint }
        }
    }
}
