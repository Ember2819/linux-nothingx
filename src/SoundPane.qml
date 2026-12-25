import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: pane
    readonly property int noise: backend.values.noise ?? -1
    readonly property bool cancelling: noise >= 1 && noise <= 4
    readonly property int preset: backend.values.preset ?? -1
    readonly property bool editable: !backend.busy && !backend.ringing && !backend.fitting
    spacing: 0
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 15
        Ink { text: qsTr("Noise control"); size: 20; strong: true; Layout.fillWidth: true }
        Ink { visible: pane.noise < 0; text: qsTr("Unavailable"); size: 13; color: Skin.faint }
    }
    RowLayout {
        spacing: 8
        Repeater {
            model: [qsTr("Cancellation"), qsTr("Transparency"), qsTr("Off")]
            delegate: Pad {
                required property int index
                required property string modelData
                objectName: "mode" + index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: 82
                stacked: true
                selected: index === 0 ? pane.cancelling : pane.noise === (index === 1 ? 7 : 5)
                text: modelData
                symbol: ["anc","pass","off"][index]
                enabled: pane.editable && pane.noise >= 0
                onClicked: backend.set("noise", [backend.values.strength ?? 4, 7, 5][index])
            }
        }
    }
    RowLayout {
        visible: pane.cancelling
        Layout.topMargin: 10
        spacing: 4
        Repeater {
            model: [qsTr("Low"), qsTr("Mid"), qsTr("High"), qsTr("Adaptive")]
            delegate: Pad {
                required property int index
                required property string modelData
                objectName: "strength" + index
                readonly property int mode: [3,2,1,4][index]
                Layout.preferredWidth: 1
                Layout.fillWidth: true
                compact: true
                flat: mode !== pane.noise
                text: modelData
                ink: mode === pane.noise ? Skin.accent : Skin.faint
                enabled: pane.editable
                onClicked: backend.set("noise", mode)
            }
        }
    }
    Rule { Layout.fillWidth: true; Layout.topMargin: 20; Layout.bottomMargin: 18 }
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 13
        Ink { text: qsTr("Equalizer"); size: 20; strong: true; Layout.fillWidth: true }
        Ink { visible: pane.preset < 0; text: qsTr("Unavailable"); size: 13; color: Skin.faint }
        Pad {
            objectName: "custom"
            symbol: "device"
            text: qsTr("Custom")
            compact: true
            flat: pane.preset !== 6
            ink: pane.preset === 6 ? Skin.accent : Skin.faint
            enabled: pane.editable && pane.preset >= 0
            onClicked: backend.set("preset", 6)
        }
    }
    GridLayout {
        columns: pane.width < 370 ? 2 : 3
        Layout.fillWidth: true
        rowSpacing: 8
        columnSpacing: 8
        Repeater {
            model: ["Dirac Opteo", qsTr("Rock"), qsTr("Electronic"), qsTr("Pop"), qsTr("Vocals"), qsTr("Classical")]
            delegate: Pad {
                id: eq
                required property int index
                required property string modelData
                objectName: "preset" + index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: 55
                selected: index === pane.preset
                enabled: pane.preset >= 0 && pane.editable
                text: modelData
                onClicked: backend.set("preset", index)
                contentItem: RowLayout {
                    spacing: 8
                    Item { Layout.fillWidth: true; Layout.minimumWidth: 0 }
                    Row {
                        spacing: 2
                        Layout.preferredHeight: 18
                        visible: eq.width >= 118
                        Repeater {
                            model: [[6,12,18,12,6],[18,12,6,10,16],[16,7,11,18,8],[6,14,17,10,12],[5,10,17,15,5],[14,9,5,9,14]][eq.index] || []
                            delegate: Rectangle {
                                required property int modelData
                                width: 2
                                height: modelData
                                y: (18-height)/2
                                color: eq.selected ? Skin.accentInk : Skin.faint
                            }
                        }
                    }
                    Ink {
                        text: eq.text
                        size: 14
                        strong: true
                        minimumPixelSize: 11
                        fontSizeMode: Text.HorizontalFit
                        color: eq.ink
                        Layout.maximumWidth: eq.width - (eq.width >= 118 ? 38 : 15)
                    }
                    Item { Layout.fillWidth: true; Layout.minimumWidth: 0 }
                }
            }
        }
    }
    ColumnLayout {
        visible: pane.preset === 6
        Layout.topMargin: 12
        spacing: 0
        Ink {
            visible: backend.values.bassGain === undefined
            text: qsTr("Custom bands unavailable")
            color: Skin.faint
        }
        Repeater {
            model: backend.values.bassGain === undefined ? [] : [qsTr("Bass"), qsTr("Mid"), qsTr("Treble")]
            delegate: Steps {
                required property int index
                required property string modelData
                Layout.fillWidth: true
                field: ["bassGain","midGain","highGain"][index]
                caption: modelData
            }
        }
    }
    Rule { Layout.fillWidth: true; Layout.topMargin: 23; Layout.bottomMargin: 5 }
    SettingRow {
        objectName: "bass"
        Layout.fillWidth: true
        field: "bass"
        symbol: "bass"
        text: qsTr("Ultra Bass")
    }
    Steps {
        visible: backend.values.bass === 1
        field: "level"
        Layout.fillWidth: true
        Layout.bottomMargin: 10
    }
    Rule { Layout.fillWidth: true; Layout.topMargin: 4; Layout.bottomMargin: 4 }
    SettingRow {
        objectName: "spatial"
        Layout.fillWidth: true
        field: "spatial"
        symbol: "spatial"
        text: qsTr("Spatial audio")
    }
}
