import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: pane
    readonly property string stateKey: backend.stage
    readonly property bool pairing: stateKey === "unpaired" || stateKey === "scanning"
    readonly property var headings: ({
        "checking": qsTr("Checking Bluetooth…"), "off": qsTr("Bluetooth is off"),
        "missing": qsTr("No Bluetooth adapter"), "unavailable": qsTr("Bluetooth unavailable"),
        "unpaired": qsTr("Pair your buds"), "scanning": qsTr("Searching for buds…"),
        "paired": qsTr("Connect your buds"), "found": qsTr("Buds found"),
        "pairing": qsTr("Pairing…"), "connecting": qsTr("Connecting…"),
        "linking": qsTr("Reading your buds…"), "failed": qsTr("No response")
    })
    readonly property var buttons: ({
        "unpaired": qsTr("Search for buds"), "scanning": qsTr("Stop search"),
        "off": qsTr("Turn on Bluetooth"), "found": qsTr("Pair and connect"), "paired": qsTr("Connect")
    })
    readonly property bool waiting: ["checking","pairing","connecting","linking"].includes(stateKey)
    spacing: 0
    Item { Layout.fillHeight: true; Layout.minimumHeight: 20 }
    Glyph {
        id: bluetoothMark
        symbol: "bluetooth"
        ink: Skin.accent
        implicitWidth: 34
        implicitHeight: 34
        Layout.bottomMargin: 18
        SequentialAnimation on opacity {
            running: pane.waiting || pane.stateKey === "scanning"
            loops: Animation.Infinite
            NumberAnimation { from: 1; to: 0.35; duration: 600 }
            NumberAnimation { from: 0.35; to: 1; duration: 600 }
            onStopped: bluetoothMark.opacity = 1
        }
    }
    Ink {
        size: 33
        strong: true
        font.letterSpacing: -0.9
        text: pane.headings[pane.stateKey] || ""
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        Layout.bottomMargin: 24
    }
    Repeater {
        model: pane.pairing ? [qsTr("Put both earbuds in the case and leave the lid open."),
                                qsTr("Hold the case setup button for 2 seconds to enter pairing mode.")] : []
        delegate: RowLayout {
            required property int index
            required property string modelData
            spacing: 16
            Layout.fillWidth: true
            Layout.bottomMargin: 16
            Ink {
                text: "0" + Skin.number(index+1,0)
                mono: true
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 3
                size: 13
                color: Skin.accent
            }
            Ink {
                Layout.fillWidth: true
                text: modelData
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                size: 17
                lineHeight: 1.2
            }
        }
    }
    Ink {
        visible: !pane.pairing
        Layout.fillWidth: true
        size: 16
        lineHeight: 1.25
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        color: Skin.faint
        text: pane.stateKey === "failed" ? qsTr("Open the case and close any other earbud control app, then try again.")
            : pane.stateKey === "off" ? qsTr("Turn on Bluetooth to connect your CMF Buds Pro 2.")
            : pane.stateKey === "missing" ? qsTr("Connect a Bluetooth adapter and try again.")
            : pane.stateKey === "unavailable" ? qsTr("Check that the Bluetooth service is running.")
            : pane.stateKey === "found" ? qsTr("Make sure these are your CMF Buds Pro 2 before pairing.")
            : qsTr("Keep the charging case open and close to your computer.")
    }
    Ink {
        visible: !!backend.address
        Layout.topMargin: 10
        text: backend.address
        mono: true
        color: Skin.faint
    }
    Ink {
        Layout.fillWidth: true
        visible: !!text
        color: theme.colors.red
        Layout.topMargin: 12
        text: backend.error
        wrapMode: Text.Wrap
        elide: Text.ElideNone
    }
    Pad {
        objectName: "connect"
        Layout.fillWidth: true
        Layout.topMargin: 18
        visible: !pane.waiting
        implicitHeight: 48
        selected: true
        text: pane.buttons[pane.stateKey] || qsTr("Try again")
        symbol: pane.stateKey === "scanning" ? "close" : pane.stateKey === "unpaired" ? "search" : "bluetooth"
        onClicked: backend.connectDevice()
    }
    Item { Layout.fillHeight: true; Layout.minimumHeight: 28 }
    Rule { Layout.fillWidth: true }
    Pad {
        objectName: "preview"
        Layout.fillWidth: true
        Layout.topMargin: 14
        flat: true
        enabled: !pane.waiting && pane.stateKey !== "scanning"
        text: qsTr("Preview controls")
        symbol: "sound"
        hint: qsTr("Try the controls with sample data")
        onClicked: backend.togglePreview()
    }
}
