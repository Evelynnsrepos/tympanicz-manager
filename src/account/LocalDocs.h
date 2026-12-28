// LocalDocs: turns the syncable parts of this device's data into sync documents
// (key -> JSON value) and writes incoming documents back. Only allow-listed settings and the
// user's theme files, mixed playlists, queues and audiobook requests sync; logins, downloads, window state and device paths never do.
#pragma once

#include <QJsonValue>
#include <QMap>
#include <QString>
#include <QStringList>

namespace LocalDocs {
bool syncable(const QString &key);
QMap<QString, QJsonValue> collect();   // every syncable document on this device right now
QStringList files(const QString &kind);   // file names of a kind that has its own folder ("theme", "mix", ...)
QJsonValue read(const QString &key);   // Undefined if missing
void write(const QString &key, const QJsonValue &value, bool deleted);
QString fingerprint(const QJsonValue &value);   // short hash to spot local edits
}
