// Profile implementation: id creation, export of settings + JSON data files, local wipe.
#include "account/Profile.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>

namespace {
QString dataDir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); }
}

Profile::Profile(QObject *parent) : QObject(parent)
{
    QSettings s;
    m_id = s.value("profile/id").toString();
    if (m_id.isEmpty()) {
        m_id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        s.setValue("profile/id", m_id);
        s.setValue("profile/created", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    }
    m_name = s.value("profile/name").toString();
}

void Profile::setName(const QString &name)
{
    if (name == m_name)
        return;
    m_name = name;
    QSettings().setValue("profile/name", name);
    emit nameChanged();
}

void Profile::adoptId(const QString &id)
{
    if (id.isEmpty() || id == m_id)
        return;
    m_id = id;
    QSettings().setValue("profile/id", id);
    emit idChanged();
}

QByteArray Profile::exportJson() const
{
    QSettings s;
    QJsonObject settings;
    for (const QString &key : s.allKeys())
        if (!key.startsWith("secrets/"))   // Android keeps logins here (SecretStore); never export them
            settings.insert(key, QJsonValue::fromVariant(s.value(key)));

    // JSON files the app keeps (progress queue, user themes). Media and caches are left out:
    // they are copies of server content, not data about the user.
    QJsonObject files;
    QDirIterator it(dataDir(), {"*.json"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        QFile f(path);
        if (f.open(QIODevice::ReadOnly))
            files.insert(QDir(dataDir()).relativeFilePath(path), QJsonDocument::fromJson(f.readAll()).object());
    }

    const QJsonObject root{
        {"format", "tympanicz-export-1"},
        {"exportedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
        {"profile", QJsonObject{{"id", m_id}, {"name", m_name}}},
        {"settings", settings},
        {"files", files},
    };
    return QJsonDocument(root).toJson();
}

bool Profile::exportData(const QUrl &file)
{
    QSaveFile out(file.isLocalFile() ? file.toLocalFile() : file.toString());
    const bool ok = out.open(QIODevice::WriteOnly) && out.write(exportJson()) >= 0 && out.commit();
    setStatus(ok ? tr("Exported to %1").arg(out.fileName()) : tr("Export failed: %1").arg(out.errorString()));
    return ok;
}

void Profile::wipe()
{
    QSettings s;
    s.clear();
    s.sync();
    QDir(dataDir()).removeRecursively();
    QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)).removeRecursively();
}

void Profile::setStatus(const QString &s)
{
    m_status = s;
    emit statusChanged();
}
