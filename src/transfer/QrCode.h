// QrCode: draws a short text as a QR code. One fixed size is all the app needs: version 5 (37 x 37),
// error correction L, up to 106 bytes.
#pragma once

#include <QByteArray>
#include <QImage>

namespace QrCode {
constexpr int kSize = 37, kMost = 106;
// Black on white, one pixel per module, with the empty border readers need. Null when the text is too long.
QImage draw(const QByteArray &text);
}
