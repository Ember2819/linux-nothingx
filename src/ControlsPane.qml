import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: controls
    property int side: 2
    property int editing: -1
    property var rows: [qsTr("Double tap"), qsTr("Triple tap"), qsTr("Tap & hold"), qsTr("Double tap & hold"),
                        qsTr("Double tap"), qsTr("Triple tap"), qsTr("Tap & hold"), qsTr("Double tap & hold"),
                        qsTr("Rotate"), qsTr("Single press"), qsTr("Double press"), qsTr("Triple press"),
                        qsTr("Press & hold"), qsTr("Double press in calls"), qsTr("Triple press in calls")]
    property var options: ({
        1: qsTr("No action"), 2: qsTr("Play / pause"), 3: qsTr("Answer calls"), 8: qsTr("Previous track"),
        9: qsTr("Next track"), 10: qsTr("All noise modes"), 11: qsTr("Voice assistant"),
        17: qsTr("Low lag mode"), 18: qsTr("Volume up"), 19: qsTr("Volume down"),
        20: qsTr("Cancellation / off"), 21: qsTr("Transparency / off"), 22: qsTr("Transparency / cancellation"),
        23: qsTr("Volume control"), 25: qsTr("Mute / unmute mic"), 26: qsTr("Hang up / decline")
    })
    signal choose()
    spacing: 0
    Ink {
        text: qsTr("Touch controls")
        size: 20
        strong: true
        Layout.bottomMargin: 18
    }
    RowLayout {
        spacing: 8
        Repeater {
            model: [qsTr("Left"), qsTr("Right"), qsTr("Smart Dial")]
            delegate: Pad {
                required property int index
                required property string modelData
                objectName: "side" + index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                selected: controls.side === index+2
                text: modelData
                onClicked: controls.side = index + 2
            }
        }
    }
    Item { implicitHeight: 18 }
    Repeater {
        model: controls.side === 4 ? 7 : 4
        delegate: ColumnLayout {
            id: group
            required property int index
            readonly property int slot: (controls.side - 2) * 4 + index
            readonly property var action: backend.values["gesture" + slot]
            Layout.fillWidth: true
            spacing: 0
            SettingRow {
                objectName: "gesture" + group.slot
                Layout.fillWidth: true
                implicitHeight: controls.side === 4 ? 53 : 64
                text: controls.rows[group.slot] || ""
                value: controls.options[group.action] ?? qsTr("Unavailable")
                known: group.action !== undefined
                onClicked: {
                    controls.editing = group.slot
                    controls.choose()
                }
            }
            Rule { Layout.fillWidth: true }
        }
    }
    Ink {
        Layout.topMargin: 19
        Layout.fillWidth: true
        text: controls.side === 4 ? qsTr("Double press and hold the dial to lock or unlock it.")
                                 : qsTr("Tap & hold changes both earbuds together.")
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        size: 14
        color: Skin.faint
    }
}
