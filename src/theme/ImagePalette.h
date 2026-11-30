// ImagePalette: builds a full theme color set (background, surfaces, text, accent, border)
// from an image, for "colors from background image" and "accent from cover art".
// Pure functions, no I/O, so they're easy to test.
#pragma once

#include <QColor>
#include <QImage>
#include <QVariantMap>

namespace ImagePalette {

// Most characteristic vivid color of the image (falls back to the average color).
QColor accent(const QImage &image);

// Theme "colors" object (hex strings) derived from the image for a dark or light theme.
QVariantMap themeColors(const QImage &image, bool dark);

// Readable text color (near black or near white) on top of the given color.
QColor textOn(const QColor &background);

}
