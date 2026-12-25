import QtQuick
import QtQuick.Shapes

Item {
    id: icon
    property string symbol
    property color ink: Skin.text
    property real weight: 1.65
    implicitWidth: 22
    implicitHeight: 22

    // All icons use a common 24-unit grid and round joins.
    readonly property var paths: ({
        "bluetooth": "M5 6L17 17L11 22V2L17 7L5 18",
        "refresh": "M20 5V10H15 M20 10A8 8 0 1 0 19.1 16",
        "keyboard": "M3 5H21Q22 5 22 6V18Q22 19 21 19H3Q2 19 2 18V6Q2 5 3 5Z M6 9h.1M10 9h.1M14 9h.1M18 9h.1M6 12h.1M10 12h.1M14 12h.1M18 12h.1M8 15.5H16",
        "close": "M6 6L18 18M6 18L18 6",
        "sound": "M2 10V14 M6 6V18 M10 3V21 M14 8V16 M18 5V19 M22 10V14",
        "controls": "M5 18A9 9 0 1 1 19 18 M7.7 15.6A5.5 5.5 0 1 1 16.3 15.6 M9.6 21V12A2.4 2.4 0 1 1 14.4 12V14L18 17.5V21",
        "device": "M4 6H13 M17 6H20 M4 12H7 M11 12H20 M4 18H13 M17 18H20 M13 6a2 2 0 1 0 4 0a2 2 0 1 0 -4 0 M7 12a2 2 0 1 0 4 0a2 2 0 1 0 -4 0 M13 18a2 2 0 1 0 4 0a2 2 0 1 0 -4 0",
        "anc": "M2 12C5 12 5 4 8 4S12 20 16 20S19 12 22 12 M2 12C5 12 5 20 8 20S12 4 16 4S19 12 22 12",
        "pass": "M8 7Q3 12 8 17 M5 4Q-2 12 5 20 M16 7Q21 12 16 17 M19 4Q26 12 19 20 M11 12a1 1 0 1 0 2 0a1 1 0 1 0 -2 0",
        "off": "M3 12a9 9 0 1 0 18 0a9 9 0 1 0 -18 0 M5.7 18.3L18.3 5.7",
        "next": "M9 5L16 12L9 19",
        "arrow": "M4 12H20M13 5L20 12L13 19",
        "check": "M4.5 12.5L9.5 17.5L20 6.5",
        "charge": "M14 2L5 13H11L10 22L19 11H13Z",
        "bass": "M3 12a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M7 12a5 5 0 1 0 10 0a5 5 0 1 0 -10 0M11.5 12h1",
        "spatial": "M5 12a7 10 0 1 0 14 0a7 10 0 1 0 -14 0 M12 2V22 M2 12a10 4 0 1 0 20 0a10 4 0 1 0 -20 0",
        "find": "M4 12a8 8 0 1 0 16 0a8 8 0 1 0 -16 0 M12 1V6 M12 18V23 M1 12H6 M18 12H23 M11 12a1 1 0 1 0 2 0a1 1 0 1 0 -2 0",
        "fit": "M18 13C21 8 18 3 12 3C7 3 5 6 5 10 M17 15C14 16 16 21 11 21C8 21 7 19 7 17 M15 10C15 5 8.5 6 8.5 10V13Q12 12 11.5 16",
        "case": "M6 4H18Q21 4 21 7V17Q21 20 18 20H6Q3 20 3 17V7Q3 4 6 4Z M6 9a2 2 0 1 0 4 0a2 2 0 1 0 -4 0 M15 16h2",
        "buds": "M9 7a3.5 3.5 0 1 0 -3 3.4V18a1.5 1.5 0 0 0 3 0Z M15 7a3.5 3.5 0 1 1 3 3.4V18a1.5 1.5 0 0 1 -3 0Z",
        "search": "M3 10.5a7.5 7.5 0 1 0 15 0a7.5 7.5 0 1 0 -15 0M16 16L22 22",
        "lag": "M13 3L4 14H11L10 21L20 10H13Z",
        "dual": "M7 6H6a5 5 0 0 0 0 10H9 M17 6H18a5 5 0 0 1 0 10H15 M7 11H17",
        "ldac": "M4 6V18M10 6V18M4 12H10M15 6H17Q21 6 21 12Q21 18 17 18H15Z"
    })
    Shape {
        anchors.centerIn: parent
        width: 24
        height: 24
        scale: Math.min(icon.width, icon.height) / 24
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: icon.weight
            strokeColor: icon.ink
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            fillColor: "transparent"
            PathSvg { path: icon.paths[icon.symbol] || "" }
        }
    }
}
