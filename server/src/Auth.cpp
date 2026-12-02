// Auth implementation.
#include "Auth.h"

#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QStringList>

namespace {
constexpr int kIterations = 600000;   // OWASP 2023 figure for PBKDF2-HMAC-SHA256

QByteArray randomBytes(int n)
{
    QByteArray b(n, Qt::Uninitialized);
    QRandomGenerator::system()->fillRange(reinterpret_cast<quint32 *>(b.data()), n / 4);
    return b;
}

QByteArray derive(const QString &password, const QByteArray &salt, int iterations)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(), salt, iterations, 32);
}

bool sameBytes(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    unsigned char diff = 0;   // constant time
    for (int i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}
}

QString Auth::hashPassword(const QString &password)
{
    const QByteArray salt = randomBytes(16);
    return QStringLiteral("pbkdf2-sha256$%1$%2$%3").arg(kIterations)
        .arg(QString::fromLatin1(salt.toBase64()), QString::fromLatin1(derive(password, salt, kIterations).toBase64()));
}

bool Auth::verifyPassword(const QString &password, const QString &stored)
{
    const QStringList p = stored.split('$');
    if (p.size() != 4 || p[0] != "pbkdf2-sha256")
        return false;
    return sameBytes(derive(password, QByteArray::fromBase64(p[2].toLatin1()), p[1].toInt()),
                     QByteArray::fromBase64(p[3].toLatin1()));
}

QString Auth::newToken()
{
    return QString::fromLatin1(randomBytes(32).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

QString Auth::tokenHash(const QString &token)
{
    return QString::fromLatin1(QCryptographicHash::hash(token.toUtf8(), QCryptographicHash::Sha256).toHex());
}

bool Auth::passwordAcceptable(const QString &password)
{
    return password.size() >= 10 && password.size() <= 1024;
}

bool LoginLimiter::blocked(const QString &username) const
{
    const auto it = m_fails.constFind(username);
    return it != m_fails.cend() && it->until.isValid() && it->until > QDateTime::currentDateTimeUtc();
}

void LoginLimiter::failed(const QString &username)
{
    Fails &f = m_fails[username];
    if (++f.count >= 5)   // 5 wrong tries -> wait 1 minute, doubling up to 1 hour
        f.until = QDateTime::currentDateTimeUtc().addSecs(qMin(3600, 60 << qMin(6, f.count - 5)));
}
