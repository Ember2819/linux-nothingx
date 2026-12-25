import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1060
    height: 740
    minimumWidth: 370
    minimumHeight: 450
    visible: true
    title: "Nothing X"
    color: Skin.paper
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    readonly property bool online: backend.stage === "ready" || backend.preview
    readonly property bool narrow: width < 758
    readonly property bool usable: online && !sheet.visible
    property int page: 0
    readonly property var tabs: [qsTr("Sound"), qsTr("Controls"), qsTr("Device")]
    function navigate(tab: int) {
        page = tab
        view.contentY = narrow ? showcase.height : 0
    }
    function showSheet(action: string) {
        sheet.action = action
        sheet.open()
    }
    function cycle() {
        const n = backend.values.noise
        backend.set("noise", n === 7 ? 5 : n === 5 ? (backend.values.strength ?? 4) : 7)
    }
    onOnlineChanged: {
        page = 0
        view.forceActiveFocus()
        view.contentY = 0
        if (sheet.visible) sheet.close()
    }
    Shortcut { sequence: "1"; enabled: win.usable; onActivated: win.navigate(0) }
    Shortcut { sequence: "2"; enabled: win.usable; onActivated: win.navigate(1) }
    Shortcut { sequence: "3"; enabled: win.usable; onActivated: win.navigate(2) }
    Shortcut { sequence: "D"; enabled: win.usable; onActivated: { controls.side = 4; win.navigate(1) } }
    Shortcut { sequence: "Space"; enabled: !sheet.visible && !win.activeFocusItem?.activeFocusOnTab; onActivated: win.online ? win.cycle() : backend.connectDevice() }
    Shortcut { sequence: "N"; enabled: win.usable; onActivated: backend.set("noise", backend.values.strength ?? 4) }
    Shortcut { sequence: "T"; enabled: win.usable; onActivated: backend.set("noise", 7) }
    Shortcut { sequence: "O"; enabled: win.usable; onActivated: backend.set("noise", 5) }
    Shortcut { sequence: "R"; enabled: !sheet.visible && !backend.preview; onActivated: backend.refresh() }
    Shortcut { sequence: "P"; enabled: !sheet.visible && (!win.online || backend.preview); onActivated: backend.togglePreview() }
    Shortcut { sequence: "Q"; onActivated: win.close() }
    Shortcut { sequence: "?"; enabled: !sheet.visible || sheet.action === "help"; onActivated: sheet.visible ? sheet.close() : win.showSheet("help") }
    Shortcut { sequences: [StandardKey.Undo]; enabled: win.usable; onActivated: backend.undo(false) }
    Shortcut { sequences: [StandardKey.Redo]; enabled: win.usable; onActivated: backend.undo(true) }
    onClosing: if (backend.ringing) backend.ring(0)

    ColumnLayout {
        anchors.fill: parent
        LayoutMirroring.enabled: Skin.rtl
        LayoutMirroring.childrenInherit: true
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: win.narrow ? 14 : 30
            Layout.rightMargin: win.narrow ? 12 : 20
            Layout.preferredHeight: 63
            spacing: 7
            Wordmark {
                visible: win.width >= 510
                Layout.alignment: Qt.AlignVCenter
            }
            Image {
                visible: win.width < 510
                source: "qrc:/nothingx.svg"
                sourceSize.width: 30
                sourceSize.height: 30
            }
            Item { Layout.fillWidth: true }
            Rectangle {
                implicitHeight: 8
                implicitWidth: 8
                radius: 4
                color: backend.preview ? Skin.accent : backend.bluetoothConnected ? theme.colors.green : Skin.faint
            }
            Ink {
                objectName: "connectionStatus"
                Layout.maximumWidth: win.width * (win.width < 510 ? 0.46 : 0.36)
                text: backend.preview ? qsTr("Preview mode") : backend.busy ? qsTr("Saving…") :
                      win.online ? qsTr("Connected") : backend.bluetoothConnected ? qsTr("Bluetooth connected") :
                      qsTr("Disconnected")
                size: 14
                color: backend.preview ? Skin.accent : Skin.faint
            }
            Rule { implicitWidth: 1; implicitHeight: 20; Layout.leftMargin: 8; Layout.rightMargin: 5 }
            Pad {
                visible: backend.preview
                objectName: "exitPreview"
                flat: true
                text: qsTr("Exit")
                compact: true
                symbol: "close"
                onClicked: backend.togglePreview()
            }
            Pad {
                visible: !backend.preview
                flat: true
                compact: true
                implicitWidth: 36
                symbol: "refresh"
                hint: qsTr("Refresh")
                onClicked: backend.refresh()
            }
            Pad {
                objectName: "keyboard"
                flat: true
                compact: true
                implicitWidth: 36
                symbol: "keyboard"
                iconSize: 22
                hint: qsTr("Keyboard shortcuts")
                onClicked: win.showSheet("help")
            }
        }
        Rule { Layout.fillWidth: true }
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Rectangle {
                visible: !win.narrow
                color: Skin.stage
                width: showcase.width
                anchors.left: parent.left
                height: parent.height
            }
            Flickable {
                id: view
                anchors.fill: parent
                clip: true
                contentWidth: width
                contentHeight: win.narrow ? showcase.height + panel.height : panel.height
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.VerticalFlick
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                Showcase {
                    id: showcase
                    anchors.left: parent.left
                    y: win.narrow ? 0 : view.contentY
                    width: win.narrow ? view.width : Math.round(view.width*0.432)
                    height: win.narrow ? (win.online ? 406 : 350) : view.height
                    online: win.online
                    compact: win.narrow || height < 540
                    selectedSide: win.online && win.page === 1 ? controls.side : 0
                }
                Item {
                    id: panel
                    anchors.right: parent.right
                    y: win.narrow ? showcase.height : 0
                    width: win.narrow ? view.width : view.width - showcase.width
                    readonly property int pad: Math.round(Math.max(18, Math.min(48, width * 0.074)))
                    height: Math.max(win.narrow ? 0 : view.height,
                                    (win.online ? mainPanel.implicitHeight + mainPanel.y + 30 : setup.implicitHeight + 46))
                    Rule { anchors.left: parent.left; height: parent.height; implicitWidth: 1; visible: !win.narrow }
                    Pairing {
                        id: setup
                        visible: !win.online
                        anchors.centerIn: parent
                        width: Math.min(438, parent.width - panel.pad * 2)
                        height: Math.max(implicitHeight, Math.min(490, parent.height - 46))
                    }
                    ColumnLayout {
                        id: mainPanel
                        visible: win.online
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.min(646, parent.width - panel.pad * 2)
                        y: win.narrow ? 0 : Math.max(0, (view.height-700)/3)
                        spacing: 0
                        RowLayout {
                            spacing: 0
                            Layout.fillWidth: true
                            Repeater {
                                model: win.tabs
                                delegate: Pad {
                                    required property int index
                                    required property string modelData
                                    objectName: "tab" + index
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    implicitHeight: 65
                                    flat: true
                                    text: modelData
                                    symbol: width < 114 ? "" : ["sound","controls","device"][index]
                                    iconSize: 20
                                    ink: win.page === index ? Skin.accent : Skin.faint
                                    onClicked: win.navigate(index)
                                    Rectangle {
                                        anchors.bottom: parent.bottom
                                        height: win.page === index ? 2 : 1
                                        width: parent.width
                                        color: win.page === index ? Skin.accent : Skin.line
                                    }
                                }
                            }
                        }
                        RowLayout {
                            Layout.topMargin: 14
                            visible: !!backend.error
                            Ink {
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                elide: Text.ElideNone
                                text: backend.error
                                size: 14
                                color: theme.colors.red
                            }
                            Pad { flat: true; symbol: "close"; hint: qsTr("Dismiss"); onClicked: backend.dismissError() }
                        }
                        Item { implicitHeight: 26 }
                        SoundPane { id: sound; visible: win.page === 0; Layout.fillWidth: true }
                        ControlsPane {
                            id: controls
                            visible: win.page === 1
                            Layout.fillWidth: true
                            onChoose: win.showSheet("gesture")
                        }
                        DevicePane { visible: win.page === 2; Layout.fillWidth: true; onRequest: action => win.showSheet(action) }
                    }
                }
            }
        }
    }

    Popup {
        id: sheet
        objectName: "sheet"
        property string action
        property bool acknowledged: false
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 26
        width: Math.min(450, win.width - 28)
        height: Math.min(content.implicitHeight + padding * 2, win.height - 36)
        onOpened: body.contentY = 0
        onAboutToHide: {
            if (backend.ringing) backend.ring(0)
            acknowledged = false
        }
        background: Rectangle { color: Skin.paper; border.color: Skin.line; radius: theme.radius }
        Overlay.modal: Rectangle { color: "#99000000" }
        contentItem: Flickable {
            id: body
            contentWidth: width
            contentHeight: content.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollBar {}
            ColumnLayout {
                id: content
                LayoutMirroring.enabled: Skin.rtl
                LayoutMirroring.childrenInherit: true
                width: body.width
                spacing: 9
                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 9
                    Ink {
                        Layout.fillWidth: true
                        size: 21
                        strong: true
                        wrapMode: Text.Wrap
                        elide: Text.ElideNone
                        text: ({help: qsTr("Keyboard shortcuts"), gesture: controls.rows[controls.editing],
                               fit: qsTr("Ear tip fit test"), find: qsTr("Find my earbuds"),
                               ldac: qsTr("Change LDAC setting?"), dual: qsTr("Change dual connection?")})[sheet.action] || ""
                    }
                    Pad { symbol: "close"; flat: true; compact: true; implicitWidth: 35; hint: qsTr("Close"); onClicked: sheet.close() }
                }
                Repeater {
                    model: sheet.action === "help" ? [
                        ["1 / 2 / 3", qsTr("Sound, controls, device")], ["Space", qsTr("Connect or cycle noise modes")],
                        ["N / T / O", qsTr("Cancel, transparency, off")], ["D", qsTr("Smart Dial")],
                        ["R", qsTr("Refresh")], ["P", qsTr("Enter or exit preview")],
                        ["Ctrl+Z", qsTr("Undo")], ["Ctrl+Shift+Z", qsTr("Redo")],
                        ["?", qsTr("Keyboard shortcuts")], ["Esc", qsTr("Close dialog")], ["Q", qsTr("Quit")]] : []
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Ink { Layout.fillWidth: true; text: modelData[1]; wrapMode: Text.Wrap; elide: Text.ElideNone }
                        Ink { text: modelData[0]; mono: true; color: Skin.accent; size: 14 }
                    }
                }
                Repeater {
                    model: sheet.action === "gesture" ? backend.actions[controls.editing] ?? [] : []
                    delegate: Pad {
                        required property int modelData
                        objectName: "option" + modelData
                        Layout.fillWidth: true
                        text: controls.options[modelData] || ""
                        selected: backend.values["gesture" + controls.editing] === modelData
                        onClicked: {
                            backend.set("gesture" + controls.editing, modelData)
                            sheet.close()
                        }
                    }
                }
                Ink {
                    visible: !!text
                    Layout.fillWidth: true
                    text: sheet.action === "find" ? (backend.preview ? qsTr("Preview is silent.") :
                              qsTr("Remove both earbuds first. The locator tone is loud. Keep them out until it stops."))
                        : sheet.action === "fit" ? (backend.error || (backend.preview ? qsTr("Preview is silent.") :
                              qsTr("Put both buds in your ears. A short sound will check the seal.")))
                        : ["ldac", "dual"].includes(sheet.action) ? qsTr("Changing this setting may reconnect your buds and interrupt audio.") : ""
                    lineHeight: 1.22
                    wrapMode: Text.Wrap
                    elide: Text.ElideNone
                    color: Skin.faint
                    Layout.bottomMargin: 10
                }
                Pad {
                    objectName: "confirm"
                    visible: ["ldac", "dual"].includes(sheet.action)
                    Layout.fillWidth: true
                    selected: true
                    text: qsTr("Apply change")
                    onClicked: {
                        backend.set(sheet.action, backend.values[sheet.action] ? 0 : 1)
                        sheet.close()
                    }
                }
                Pad {
                    objectName: "acknowledge"
                    visible: sheet.action === "find" && !sheet.acknowledged
                    text: qsTr("Both earbuds are out")
                    Layout.fillWidth: true
                    onClicked: sheet.acknowledged = true
                }
                RowLayout {
                    visible: sheet.action === "find" && sheet.acknowledged && !backend.ringing
                    Repeater {
                        model: [qsTr("Ring left"), qsTr("Ring right")]
                        delegate: Pad {
                            required property int index
                            required property string modelData
                            objectName: "ring" + index
                            text: modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            onClicked: backend.ring(2+index)
                        }
                    }
                }
                Pad {
                    objectName: "stopRing"
                    visible: !!backend.ringing
                    selected: true
                    text: qsTr("Stop ringing")
                    Layout.fillWidth: true
                    onClicked: backend.ring(0)
                }
                RowLayout {
                    visible: sheet.action === "fit" && backend.values.fitLeft !== undefined
                    Repeater {
                        model: [qsTr("Left"),qsTr("Right")]
                        delegate: Ink {
                            required property int index
                            required property string modelData
                            readonly property int result: backend.values[index ? "fitRight" : "fitLeft"] ?? 2
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            elide: Text.ElideNone
                            text: qsTr("%1 · %2").arg(modelData).arg([qsTr("Good seal"),qsTr("Adjust tip"),qsTr("Try again")][result])
                        }
                    }
                }
                Pad {
                    objectName: "startFit"
                    visible: sheet.action === "fit"
                    selected: true
                    Layout.fillWidth: true
                    enabled: !backend.fitting
                    text: backend.fitting ? qsTr("Testing…") : qsTr("Start test")
                    onClicked: backend.fitTest()
                }
            }
        }
    }
}
