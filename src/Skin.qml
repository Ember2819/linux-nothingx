pragma Singleton
import QtQuick

QtObject {
    readonly property color paper: theme.background
    readonly property color text: theme.colors.bright_fg || theme.foreground
    readonly property color accent: theme.accent
    readonly property color accentInk: theme.accentForeground
    readonly property color faint: mix(paper, text, 0.68)
    readonly property color line: mix(paper, text, 0.15)
    readonly property color surface: mix(paper, text, 0.062)
    readonly property color hover: mix(paper, text, 0.115)
    readonly property color stage: theme.light ? Qt.darker(paper, 1.035) : Qt.darker(paper, 1.32)
    readonly property string mono: "JetBrainsMono Nerd Font"
    readonly property string sans: "Adwaita Sans"
    readonly property bool rtl: !!translator.language && Qt.locale().textDirection === Qt.RightToLeft
    function mix(a: color, b: color, t: real): color {
        return Qt.rgba(a.r+(b.r-a.r)*t, a.g+(b.g-a.g)*t, a.b+(b.b-a.b)*t, 1)
    }
    function number(v: real, digits: int): string {
        const language = translator.language
        return v.toLocaleString(language ? Qt.locale() : Qt.locale("en"), "f", digits)
    }
}
