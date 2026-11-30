// ImagePalette implementation: downsample, bucket pixels by hue, pick the strongest
// vivid bucket as accent, and derive background/surface/text tones from the image's mood.
#include "ImagePalette.h"

#include <QtMath>
#include <array>

namespace {

struct Bucket { double r = 0, g = 0, b = 0, weight = 0; };

QColor hsl(double h, double s, double l)
{
    return QColor::fromHslF(float(h < 0 ? 0 : h), float(qBound(0.0, s, 1.0)), float(qBound(0.0, l, 1.0)));
}

double luminance(const QColor &c)
{
    auto lin = [](double v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
}

QColor averageColor(const QImage &small)
{
    double r = 0, g = 0, b = 0, n = 0;
    for (int y = 0; y < small.height(); ++y)
        for (int x = 0; x < small.width(); ++x) {
            const QColor c = small.pixelColor(x, y);
            if (c.alphaF() < 0.5)
                continue;
            r += c.redF(); g += c.greenF(); b += c.blueF(); ++n;
        }
    return n > 0 ? QColor::fromRgbF(float(r / n), float(g / n), float(b / n)) : QColor(Qt::gray);
}

QImage downsample(const QImage &image)
{
    return image.isNull() ? image
                          : image.scaled(48, 48, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                                 .convertToFormat(QImage::Format_ARGB32);
}

}

namespace ImagePalette {

QColor accent(const QImage &image)
{
    const QImage small = downsample(image);
    if (small.isNull())
        return QColor("#b48cff");
    std::array<Bucket, 12> buckets{};
    for (int y = 0; y < small.height(); ++y)
        for (int x = 0; x < small.width(); ++x) {
            const QColor c = small.pixelColor(x, y);
            const float s = c.hsvSaturationF(), v = c.valueF();
            if (c.alphaF() < 0.5 || s < 0.25f || v < 0.3f)
                continue;   // greys and near-black pixels don't make good accents
            const int h = qBound(0, int(c.hsvHueF() * 12), 11);
            const double w = s * v;   // favour vivid, bright pixels
            Bucket &bk = buckets[size_t(h)];
            bk.r += c.redF() * w; bk.g += c.greenF() * w; bk.b += c.blueF() * w; bk.weight += w;
        }
    const Bucket *best = nullptr;
    for (const Bucket &bk : buckets)
        if (bk.weight > 0 && (!best || bk.weight > best->weight))
            best = &bk;
    if (!best)
        return averageColor(small);
    return QColor::fromRgbF(float(best->r / best->weight), float(best->g / best->weight), float(best->b / best->weight));
}

QColor textOn(const QColor &background)
{
    return luminance(background) > 0.4 ? QColor("#15131b") : QColor("#f4f2fa");
}

QVariantMap themeColors(const QImage &image, bool dark)
{
    const QImage small = downsample(image);
    const QColor avg = averageColor(small);
    const double hue = avg.hslHueF();
    const double sat = qMin(0.35, double(avg.hslSaturationF()));

    QColor acc = accent(image);
    // Keep the accent readable against the background: light enough on dark themes and vice versa.
    const double accL = acc.lightnessF();
    acc = hsl(acc.hslHueF(), qMax(0.45, double(acc.hslSaturationF())),
              dark ? qMax(accL, 0.62) : qMin(accL, 0.45));

    const QVariantMap c{
        {"background", hsl(hue, sat, dark ? 0.07 : 0.96).name()},
        {"surface", hsl(hue, sat, dark ? 0.12 : 0.995).name()},
        {"surfaceAlt", hsl(hue, sat, dark ? 0.17 : 0.92).name()},
        {"border", hsl(hue, sat, dark ? 0.25 : 0.84).name()},
        {"text", hsl(hue, 0.15, dark ? 0.94 : 0.11).name()},
        {"textMuted", hsl(hue, 0.12, dark ? 0.66 : 0.40).name()},
        {"accent", acc.name()},
        {"accentText", textOn(acc).name()},
    };
    return c;
}

}
