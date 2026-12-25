import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: device
    signal request(string action)
    spacing: 0
    Ink {
        text: qsTr("Device settings")
        size: 20
        strong: true
        Layout.bottomMargin: 12
    }
    Repeater {
        model: [qsTr("In-ear detection"), qsTr("Low lag mode"), qsTr("Dual connection"), qsTr("High-quality audio (LDAC)")]
        delegate: ColumnLayout {
            required property int index
            required property string modelData
            spacing: 0
            Layout.fillWidth: true
            SettingRow {
                objectName: field
                Layout.fillWidth: true
                symbol: ["fit","lag","dual","ldac"][index]
                field: ["wear","lag","dual","ldac"][index]
                immediate: index < 2
                text: modelData
                onClicked: if (index >= 2) device.request(field)
            }
            Rule { Layout.fillWidth: true }
        }
    }
    Ink {
        text: qsTr("Tools")
        size: 20
        strong: true
        Layout.topMargin: 26
        Layout.bottomMargin: 10
    }
    SettingRow {
        objectName: "find"
        Layout.fillWidth: true
        symbol: "find"
        text: qsTr("Find my earbuds")
        onClicked: device.request("find")
    }
    Rule { Layout.fillWidth: true }
    SettingRow {
        objectName: "fit"
        Layout.fillWidth: true
        symbol: "fit"
        text: qsTr("Ear tip fit test")
        onClicked: device.request("fit")
    }
    Rule { Layout.fillWidth: true; Layout.bottomMargin: 18 }
    Repeater {
        model: backend.values.dual === 1 ? backend.values.devices ?? [] : []
        delegate: RowLayout {
            required property var modelData
            spacing: 9
            Layout.fillWidth: true
            Layout.bottomMargin: 10
            Rectangle {
                implicitHeight: 7
                implicitWidth: 7
                radius: 3.5
                color: modelData.linked ? theme.colors.green : Skin.faint
            }
            Ink { text: modelData.name; Layout.fillWidth: true; size: 14 }
            Ink { text: modelData.linked ? qsTr("Connected") : qsTr("Paired"); color: Skin.faint; size: 14 }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        Ink { text: qsTr("Firmware"); Layout.fillWidth: true; color: Skin.faint }
        Ink { text: backend.values.firmware || "—"; mono: true; color: Skin.faint; size: 14 }
    }
    RowLayout {
        visible: !!backend.address
        Layout.fillWidth: true
        Layout.topMargin: 10
        Ink { text: qsTr("Bluetooth address"); Layout.fillWidth: true; color: Skin.faint }
        Ink { text: backend.address; mono: true; color: Skin.faint; size: 14 }
    }
}
