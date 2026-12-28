// Curve25519 implementation: the scalar multiplication of TweetNaCl (public domain, Bernstein, van Gastel,
// Janssen, Lange, Schwabe, Smetsers; tweetnacl.cr.yp.to) with its names. No branch or index depends on a secret.
// Here because Qt offers no key exchange that works on every platform. Checked with the RFC's vectors in tests/test_transfer.cpp.
#include "transfer/Curve25519.h"

#include <QRandomGenerator>
#include <algorithm>

namespace {
using gf = qint64[16];   // a number modulo 2^255-19, in 16 limbs of 16 bits
const gf k121665 = {0xDB41, 1};

void carry(gf o)
{
    for (int i = 0; i < 16; ++i) {
        o[i] += 65536;
        const qint64 c = o[i] >> 16;
        o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
        o[i] -= c * 65536;
    }
}

void swapIf(gf p, gf q, int b)
{
    const qint64 c = ~(qint64(b) - 1);
    for (int i = 0; i < 16; ++i) {
        const qint64 t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

void pack(uchar *o, const gf n)
{
    gf m, t;
    std::copy(n, n + 16, t);
    carry(t);
    carry(t);
    carry(t);
    for (int j = 0; j < 2; ++j) {
        m[0] = t[0] - 0xffed;
        for (int i = 1; i < 15; ++i) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        const int b = (m[15] >> 16) & 1;
        m[14] &= 0xffff;
        swapIf(t, m, 1 - b);
    }
    for (int i = 0; i < 16; ++i) {
        o[2 * i] = uchar(t[i] & 0xff);
        o[2 * i + 1] = uchar(t[i] >> 8);
    }
}

void unpack(gf o, const uchar *n)
{
    for (int i = 0; i < 16; ++i)
        o[i] = n[2 * i] + (qint64(n[2 * i + 1]) << 8);
    o[15] &= 0x7fff;
}

void add(gf o, const gf a, const gf b) { for (int i = 0; i < 16; ++i) o[i] = a[i] + b[i]; }
void sub(gf o, const gf a, const gf b) { for (int i = 0; i < 16; ++i) o[i] = a[i] - b[i]; }

void mul(gf o, const gf a, const gf b)
{
    qint64 t[31] = {};
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 16; ++j)
            t[i + j] += a[i] * b[j];
    for (int i = 0; i < 15; ++i)
        t[i] += 38 * t[i + 16];
    std::copy(t, t + 16, o);
    carry(o);
    carry(o);
}

void invert(gf o, const gf in)
{
    gf c;
    std::copy(in, in + 16, c);
    for (int a = 253; a >= 0; --a) {
        mul(c, c, c);
        if (a != 2 && a != 4)
            mul(c, c, in);
    }
    std::copy(c, c + 16, o);
}
}

QByteArray Curve25519::newSecret()
{
    QByteArray s(32, 0);
    QRandomGenerator::system()->generate(s.begin(), s.end());
    return s;
}

QByteArray Curve25519::multiply(const QByteArray &secret, const QByteArray &point)
{
    if (secret.size() != 32 || point.size() != 32)
        return {};
    uchar z[32];
    std::copy(secret.begin(), secret.end(), z);
    z[31] = (z[31] & 127) | 64;
    z[0] &= 248;
    gf x, a = {1}, b, c = {}, d = {1}, e, f;
    unpack(x, reinterpret_cast<const uchar *>(point.constData()));
    std::copy(x, x + 16, b);
    for (int i = 254; i >= 0; --i) {
        const int r = (z[i >> 3] >> (i & 7)) & 1;
        swapIf(a, b, r);
        swapIf(c, d, r);
        add(e, a, c);
        sub(a, a, c);
        add(c, b, d);
        sub(b, b, d);
        mul(d, e, e);
        mul(f, a, a);
        mul(a, c, a);
        mul(c, b, e);
        add(e, a, c);
        sub(a, a, c);
        mul(b, a, a);
        sub(c, d, f);
        mul(a, c, k121665);
        add(a, a, d);
        mul(c, c, a);
        mul(a, d, f);
        mul(d, b, x);
        mul(b, e, e);
        swapIf(a, b, r);
        swapIf(c, d, r);
    }
    invert(c, c);
    mul(a, a, c);
    QByteArray out(32, 0);
    pack(reinterpret_cast<uchar *>(out.data()), a);
    return out;
}

QByteArray Curve25519::publicKey(const QByteArray &secret) { return multiply(secret, QByteArray(1, 9) + QByteArray(31, 0)); }
