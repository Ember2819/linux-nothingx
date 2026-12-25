#pragma once

#include <QQuickImageProvider>

// Render the green finish using the same surface detail and lighting as the
// other finishes. Qt caches each view and the bundled artwork stays unchanged.
class GreenFinish final : public QQuickImageProvider {
public:
    GreenFinish() : QQuickImageProvider(Image, ForceAsynchronousImageLoading) {}

    QImage requestImage(const QString &id, QSize *size, const QSize &) override {
        if (id != "left.png" && id != "right.png" && id != "case.png")
            return {};
        QImage surface = QImage(":/buds/orange_" + id).convertToFormat(QImage::Format_ARGB32);
        if (size)
            *size = surface.size();

        // Only the warm pigment changes. Neutral highlights and the silver
        // Smart Dial have equal red and blue channels, so their weight is zero.
        for (int y = 0; y < surface.height(); ++y) {
            auto *row = reinterpret_cast<QRgb *>(surface.scanLine(y));
            for (int x = 0; x < surface.width(); ++x) {
                const QRgb p = row[x];
                const int base = qBlue(p);
                const int pigment = qRed(p) - base;
                if (pigment > 0 && qAlpha(p))
                    row[x] = qRgba(qMax(0, base - pigment * 17 / 100), base + pigment * 58 / 100,
                                   base + pigment * 34 / 100, qAlpha(p));
            }
        }
        return surface;
    }
};
