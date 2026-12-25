import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: meter
    required property string field
    property string caption: ""
    readonly property bool boost: field === "level"
    readonly property int current: backend.values[field] ?? 0
    spacing: 10
    implicitHeight: 35
    enabled: !backend.busy && backend.values[field] !== undefined && !backend.ringing && !backend.fitting
    Ink {
        visible: !!meter.caption
        text: meter.caption
        Layout.preferredWidth: 62
        size: 14
    }
    Slider {
        id: slider
        objectName: meter.field
        Layout.fillWidth: true
        implicitHeight: 35
        Accessible.name: meter.caption || qsTr("Ultra Bass")
        from: meter.boost ? 0 : -6
        to: meter.boost ? 10 : 6
        stepSize: 1
        snapMode: Slider.SnapAlways
        leftPadding: 7
        rightPadding: 7
        value: meter.current
        onPressedChanged: {
            if (!pressed && enabled)
                backend.set(meter.field, Math.round(value))
        }
        // The slider can finish at a new value without the device accepting it.
        // Return to the confirmed reading after each transaction.
        Connections {
            target: backend
            function onChanged() {
                if (!slider.pressed && !backend.busy)
                    slider.value = backend.values[meter.field] ?? 0
            }
        }
        background: Item {
            x: slider.leftPadding
            y: slider.height/2 - 8
            width: slider.availableWidth
            height: 16
            LayoutMirroring.enabled: false
            Rectangle {
                width: parent.width
                height: 3
                anchors.verticalCenter: parent.verticalCenter
                color: Skin.line
            }
            Rectangle {
                width: slider.position * parent.width
                x: slider.mirrored ? parent.width - width : 0
                height: 3
                anchors.verticalCenter: parent.verticalCenter
                color: Skin.accent
            }
            Repeater {
                model: slider.to - slider.from + 1
                delegate: Rectangle {
                    required property int index
                    width: 2
                    height: !meter.boost && index === 6 ? 15 : 8
                    x: (slider.mirrored ? 1-index/(slider.to-slider.from) : index/(slider.to-slider.from))*parent.width - 1
                    anchors.verticalCenter: parent.verticalCenter
                    color: index <= slider.value-slider.from ? Skin.accent : Skin.line
                }
            }
        }
        handle: Rectangle {
            x: slider.leftPadding + slider.visualPosition * slider.availableWidth - width/2
            y: (slider.height-height)/2
            implicitWidth: slider.pressed ? 18 : 15
            implicitHeight: implicitWidth
            radius: width/2
            color: Skin.accent
            border.color: Skin.text
            border.width: slider.visualFocus ? 2 : 0
        }
    }
    Ink {
        Layout.preferredWidth: meter.boost ? 40 : 60
        horizontalAlignment: Text.AlignRight
        mono: true
        size: 14
        text: meter.boost ? Skin.number(slider.value/2, 1) : qsTr("%1 dB").arg(Skin.number(slider.value,0))
    }
}
