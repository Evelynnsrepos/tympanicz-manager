// Curve25519: the X25519 key exchange (RFC 7748). Two devices each make a random secret, swap the public halves
// and get the same shared key, which can't be worked out from what went over the network.
#pragma once

#include <QByteArray>

namespace Curve25519 {
QByteArray newSecret();                                                    // 32 random bytes
QByteArray multiply(const QByteArray &secret, const QByteArray &point);    // 32 bytes each
QByteArray publicKey(const QByteArray &secret);
}
