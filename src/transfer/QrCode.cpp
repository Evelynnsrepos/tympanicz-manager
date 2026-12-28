// QrCode implementation (ISO 18004): data and Reed-Solomon bytes, the fixed patterns, the zigzag and mask 0.
#include "transfer/QrCode.h"

#include <cstdlib>

namespace {
constexpr int kData = 108, kCheck = 26, kBorder = 4;

int times(int x, int y)   // in GF(2^8) modulo 0x11D
{
    int z = 0;
    for (int i = 7; i >= 0; --i)
        z = (z << 1) ^ ((z >> 7) * 0x11D) ^ (((y >> i) & 1) * x);
    return z;
}

QByteArray codewords(const QByteArray &text)
{
    // Mode 4 (bytes), one byte of length, the text, four zero bits: everything sits half a byte off.
    QByteArray all;
    int left = 0x4;
    const auto put = [&](int byte) {
        all.append(char(left << 4 | byte >> 4));
        left = byte & 15;
    };
    put(int(text.size()));
    for (const char c : text)
        put(uchar(c));
    all.append(char(left << 4));
    for (int pad = 0xEC; all.size() < kData; pad ^= 0xEC ^ 0x11)
        all.append(char(pad));

    int divisor[kCheck] = {};
    divisor[kCheck - 1] = 1;
    for (int i = 0, root = 1; i < kCheck; ++i, root = times(root, 2))
        for (int j = 0; j < kCheck; ++j)
            divisor[j] = times(divisor[j], root) ^ (j + 1 < kCheck ? divisor[j + 1] : 0);
    int rest[kCheck] = {};
    for (const char c : std::as_const(all)) {
        const int factor = uchar(c) ^ rest[0];
        for (int j = 0; j < kCheck; ++j)
            rest[j] = (j + 1 < kCheck ? rest[j + 1] : 0) ^ times(divisor[j], factor);
    }
    for (const int r : rest)
        all.append(char(r));
    return all;
}
}

QImage QrCode::draw(const QByteArray &text)
{
    if (text.size() > kMost)
        return {};
    bool dark[kSize][kSize] = {}, fixed[kSize][kSize] = {};
    const auto set = [&](int x, int y, bool on) {
        if (x < 0 || y < 0 || x >= kSize || y >= kSize)
            return;
        dark[y][x] = on;
        fixed[y][x] = true;
    };
    for (int i = 0; i < kSize; ++i) {   // timing lines
        set(6, i, i % 2 == 0);
        set(i, 6, i % 2 == 0);
    }
    for (const auto &[cx, cy] : {std::pair{3, 3}, std::pair{kSize - 4, 3}, std::pair{3, kSize - 4}})   // corners
        for (int dy = -4; dy <= 4; ++dy)
            for (int dx = -4; dx <= 4; ++dx) {
                const int ring = qMax(std::abs(dx), std::abs(dy));
                set(cx + dx, cy + dy, ring != 2 && ring != 4);
            }
    for (int dy = -2; dy <= 2; ++dy)   // alignment
        for (int dx = -2; dx <= 2; ++dx)
            set(30 + dx, 30 + dy, qMax(std::abs(dx), std::abs(dy)) != 1);
    int rest = 0x08;   // format: level L, mask 0, and its check bits
    for (int i = 0; i < 10; ++i)
        rest = (rest << 1) ^ ((rest >> 9) * 0x537);
    const int format = (0x08 << 10 | rest) ^ 0x5412;
    for (int i = 0; i < 15; ++i) {
        const bool on = format >> i & 1;
        i < 6 ? set(8, i, on) : i < 8 ? set(8, i + 1, on) : i == 8 ? set(7, 8, on) : set(14 - i, 8, on);
        i < 8 ? set(kSize - 1 - i, 8, on) : set(8, kSize - 15 + i, on);
    }
    set(8, kSize - 8, true);

    const QByteArray bytes = codewords(text);
    qsizetype bit = 0;
    for (int right = kSize - 1; right >= 1; right -= 2) {
        if (right == 6)
            right = 5;
        for (int step = 0; step < kSize; ++step)
            for (int x : {right, right - 1}) {
                const int y = (right + 1) & 2 ? step : kSize - 1 - step;
                if (fixed[y][x])
                    continue;
                const bool on = bit < bytes.size() * 8 && (uchar(bytes[bit >> 3]) >> (7 - (bit & 7)) & 1);
                ++bit;
                dark[y][x] = on != ((x + y) % 2 == 0);   // mask 0
            }
    }

    QImage image(kSize + 2 * kBorder, kSize + 2 * kBorder, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x)
            if (dark[y][x])
                image.setPixel(x + kBorder, y + kBorder, qRgb(0, 0, 0));
    return image;
}
