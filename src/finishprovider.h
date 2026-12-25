#pragma once

#include <QQuickImageProvider>

// Qt caches each finish and view separately. The bundled artwork stays unchanged.
class FinishProvider final : public QQuickImageProvider {
public:
    FinishProvider() : QQuickImageProvider(Image, ForceAsynchronousImageLoading) {}

    QImage requestImage(const QString &id, QSize *size, const QSize &) override {
        const QString finish = id.section('/', 0, 0);
        const QString part = id.section('/', 1);
        if ((finish != "green" && finish != "black") ||
            (part != "left.png" && part != "right.png" && part != "case.png"))
            return {};
        // The original artwork calls the dark grey finish "black".
        const bool black = finish == "black";
        const QString source = black ? ":/buds/black_" : ":/buds/orange_";
        QImage surface = QImage(source + part).convertToFormat(QImage::Format_ARGB32);
        if (size)
            *size = surface.size();

        for (int y = 0; y < surface.height(); ++y) {
            auto *row = reinterpret_cast<QRgb *>(surface.scanLine(y));
            for (int x = 0; x < surface.width(); ++x) {
                const QRgb p = row[x];
                if (!qAlpha(p))
                    continue;
                if (black) {
                    // Deepen the midtones while retaining reflections and edge detail.
                    const int light = qGray(p);
                    const int shade = light * (light + 24) / (255 + 24);
                    row[x] = qRgba(shade, shade, shade, qAlpha(p));
                    continue;
                }
                // Only the warm pigment changes for green, leaving the silver dial intact.
                const int base = qBlue(p);
                const int pigment = qRed(p) - base;
                if (pigment > 0)
                    row[x] = qRgba(qMax(0, base - pigment * 17 / 100), base + pigment * 58 / 100,
                                   base + pigment * 34 / 100, qAlpha(p));
            }
        }
        return surface;
    }
};
