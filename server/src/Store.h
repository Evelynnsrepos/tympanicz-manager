// Store: SQLite storage for the sync server. Accounts, login sessions, invite codes and the
// per-account synced documents (key -> JSON value, last write wins by updatedAt).
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QString>

class Store
{
public:
    bool open(const QString &file);   // creates the tables on first run
    QString lastError() const { return m_error; }

    // Invites: one-time codes the admin hands out, so strangers can't create accounts.
    QString createInvite();
    bool inviteExists(const QString &code) const;   // true without consuming it
    bool useInvite(const QString &code);   // true and deleted if it existed

    struct Account { QString id, username, hash; };
    bool createAccount(const Account &a);   // false if the id or username is taken
    Account accountByName(const QString &username) const;
    Account accountById(const QString &id) const;
    void deleteAccount(const QString &id);   // also removes its sessions and documents

    void addSession(const QString &tokenHash, const QString &accountId);
    QString sessionAccount(const QString &tokenHash) const;   // empty if unknown
    void removeSession(const QString &tokenHash);

    // docs: [{key, value, updatedAt (ms, client clock, decides conflicts), deleted}].
    // Each doc also has `changed` (server time). Pass the largest `changed` seen as `since`
    // next time; the filter is >= so nothing written in the same millisecond is lost
    // (a few docs may come twice, which is harmless with last-write-wins).
    QJsonArray docsSince(const QString &accountId, qint64 since) const;
    int putDocs(const QString &accountId, const QJsonArray &docs);   // returns how many were newer

private:
    bool exec(const QString &sql);

    QSqlDatabase m_db;
    QString m_error;
};
