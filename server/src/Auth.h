// Auth: password hashing (PBKDF2-SHA256 from QtNetwork), random session tokens (stored only
// as SHA-256), and a small per-username lockout against password guessing.
#pragma once

#include <QDateTime>
#include <QHash>
#include <QString>

namespace Auth {
QString hashPassword(const QString &password);
bool verifyPassword(const QString &password, const QString &stored);
QString newToken();                         // given to the client once
QString tokenHash(const QString &token);    // what the database keeps
bool passwordAcceptable(const QString &password);   // length rule only, no composition rules
}

class LoginLimiter
{
public:
    bool blocked(const QString &username) const;
    void failed(const QString &username);
    void succeeded(const QString &username) { m_fails.remove(username); }

private:
    struct Fails { int count = 0; QDateTime until; };
    QHash<QString, Fails> m_fails;
};
