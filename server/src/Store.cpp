// Store implementation: schema and the SQL for every Store call.
#include "Store.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSqlError>
#include <QSqlQuery>

namespace {
qint64 now() { return QDateTime::currentMSecsSinceEpoch(); }

QSqlQuery prepared(const QSqlDatabase &db, const QString &sql, const QVariantList &args)
{
    QSqlQuery q(db);
    q.prepare(sql);
    for (const QVariant &a : args)
        q.addBindValue(a);
    q.exec();
    return q;
}
}

bool Store::open(const QString &file)
{
    m_db = QSqlDatabase::addDatabase("QSQLITE", "store-" + file);
    m_db.setDatabaseName(file);
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        return false;
    }
    return exec("PRAGMA foreign_keys = ON")
        && exec("CREATE TABLE IF NOT EXISTS accounts (id TEXT PRIMARY KEY, username TEXT UNIQUE NOT NULL,"
                " hash TEXT NOT NULL, created INTEGER NOT NULL)")
        && exec("CREATE TABLE IF NOT EXISTS sessions (token TEXT PRIMARY KEY,"
                " account TEXT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE, created INTEGER NOT NULL)")
        && exec("CREATE TABLE IF NOT EXISTS docs (account TEXT NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,"
                " key TEXT NOT NULL, value TEXT, updated INTEGER NOT NULL, changed INTEGER NOT NULL,"
                " deleted INTEGER NOT NULL DEFAULT 0,"
                " PRIMARY KEY (account, key))")
        && exec("CREATE TABLE IF NOT EXISTS invites (code TEXT PRIMARY KEY, created INTEGER NOT NULL)");
}

bool Store::exec(const QString &sql)
{
    QSqlQuery q(m_db);
    if (q.exec(sql))
        return true;
    m_error = q.lastError().text();
    return false;
}

QString Store::createInvite()
{
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";   // no 0/O/1/I mix-ups
    QString code;
    for (int i = 0; i < 12; ++i)
        code += QChar(alphabet[QRandomGenerator::system()->bounded(32)]);
    prepared(m_db, "INSERT INTO invites (code, created) VALUES (?, ?)", {code, now()});
    return code;
}

bool Store::inviteExists(const QString &code) const
{
    return prepared(m_db, "SELECT 1 FROM invites WHERE code = ?", {code.trimmed().toUpper()}).next();
}

bool Store::useInvite(const QString &code)
{
    return prepared(m_db, "DELETE FROM invites WHERE code = ?", {code.trimmed().toUpper()}).numRowsAffected() == 1;
}

bool Store::createAccount(const Account &a)
{
    QSqlQuery q = prepared(m_db, "INSERT INTO accounts (id, username, hash, created) VALUES (?, ?, ?, ?)",
                           {a.id, a.username, a.hash, now()});
    return q.numRowsAffected() == 1;
}

Store::Account Store::accountByName(const QString &username) const
{
    QSqlQuery q = prepared(m_db, "SELECT id, username, hash FROM accounts WHERE username = ?", {username});
    return q.next() ? Account{q.value(0).toString(), q.value(1).toString(), q.value(2).toString()} : Account{};
}

Store::Account Store::accountById(const QString &id) const
{
    QSqlQuery q = prepared(m_db, "SELECT id, username, hash FROM accounts WHERE id = ?", {id});
    return q.next() ? Account{q.value(0).toString(), q.value(1).toString(), q.value(2).toString()} : Account{};
}

void Store::deleteAccount(const QString &id)
{
    // Explicit deletes as well as the cascade, so nothing survives if foreign keys are off.
    prepared(m_db, "DELETE FROM docs WHERE account = ?", {id});
    prepared(m_db, "DELETE FROM sessions WHERE account = ?", {id});
    prepared(m_db, "DELETE FROM accounts WHERE id = ?", {id});
    exec("VACUUM");   // don't leave deleted rows readable in free pages
}

void Store::addSession(const QString &tokenHash, const QString &accountId)
{
    prepared(m_db, "INSERT INTO sessions (token, account, created) VALUES (?, ?, ?)", {tokenHash, accountId, now()});
}

QString Store::sessionAccount(const QString &tokenHash) const
{
    QSqlQuery q = prepared(m_db, "SELECT account FROM sessions WHERE token = ?", {tokenHash});
    return q.next() ? q.value(0).toString() : QString();
}

void Store::removeSession(const QString &tokenHash)
{
    prepared(m_db, "DELETE FROM sessions WHERE token = ?", {tokenHash});
}

QJsonArray Store::docsSince(const QString &accountId, qint64 since) const
{
    QSqlQuery q = prepared(m_db, "SELECT key, value, updated, deleted, changed FROM docs WHERE account = ? AND changed >= ?"
                                 " ORDER BY changed", {accountId, since});
    QJsonArray out;
    while (q.next()) {
        out.append(QJsonObject{
            {"key", q.value(0).toString()},
            {"value", QJsonDocument::fromJson(q.value(1).toByteArray()).object().value("v")},
            {"updatedAt", q.value(2).toLongLong()},
            {"deleted", q.value(3).toBool()},
            {"changed", q.value(4).toLongLong()},
        });
    }
    return out;
}

int Store::putDocs(const QString &accountId, const QJsonArray &docs)
{
    int changed = 0;
    const qint64 stamp = now();   // server time, what "since" compares against
    m_db.transaction();
    for (const QJsonValue &v : docs) {
        const QJsonObject d = v.toObject();
        const QString key = d.value("key").toString();
        const qint64 updated = d.value("updatedAt").toInteger();
        if (key.isEmpty() || key.size() > 512 || updated <= 0)
            continue;
        // Wrap the value so any JSON type (string, number, object) round-trips.
        const QByteArray value = QJsonDocument(QJsonObject{{"v", d.value("value")}}).toJson(QJsonDocument::Compact);
        QSqlQuery q = prepared(m_db,
            "INSERT INTO docs (account, key, value, updated, changed, deleted) VALUES (?, ?, ?, ?, ?, ?)"
            " ON CONFLICT (account, key) DO UPDATE SET value = excluded.value, updated = excluded.updated,"
            " changed = excluded.changed, deleted = excluded.deleted WHERE excluded.updated > docs.updated",
            {accountId, key, value, updated, stamp, d.value("deleted").toBool() ? 1 : 0});
        changed += q.numRowsAffected();
    }
    m_db.commit();
    return changed;
}
