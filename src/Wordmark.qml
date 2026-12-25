import QtQuick

Canvas {
    id: mark
    implicitWidth: 155
    implicitHeight: 21
    property color ink: Skin.text
    onInkChanged: requestPaint()
    onPaint: {
        const glyphs = [[17,25,25,21,19,19,17], [14,17,17,17,17,17,14],
                        [31,4,4,4,4,4,4], [17,17,17,31,17,17,17], [14,4,4,4,4,4,14],
                        [17,25,25,21,19,19,17], [14,17,16,23,17,17,14], [17,17,10,4,10,17,17]]
        const ctx = getContext("2d")
        ctx.reset()
        for (let i = 0; i < glyphs.length; ++i) {
            ctx.fillStyle = i === 7 ? "#ff612d" : mark.ink
            for (let y = 0; y < 7; ++y) {
                for (let x = 0; x < 5; ++x) {
                    if (glyphs[i][y] & (16 >> x)) {
                        ctx.beginPath()
                        ctx.arc(1.5 + i * 18 + x * 3 + (i === 7 ? 11 : 0), 1.5 + y * 3, 1.27, 0, 2 * Math.PI)
                        ctx.fill()
                    }
                }
            }
        }
    }
}
