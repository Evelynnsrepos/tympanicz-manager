// LocalDocs implementation. Document keys:
//   "set/<settings key>"   an allow-listed QSettings value
//   "theme/<file>.json"    a user theme file from <AppData>/themes
// "theme/path" pointing into the user theme folder is stored as "@user/<file>" so it works on
// every OS.
#include "account/LocalDocs.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

namespace {
// Settings that follow the user between devices. Device-specific ones (volume, downloads,
// tray, last library, queue, file paths) stay local.
const char *const kPrefixes[] = {"trims/", "rate/", "ebook/", "cleanup/"};
const char *const kKeys[] = {"player/skipBack", "player/skipForward", "player/songCrossfade",
                             "readAloud/speed", "youtube/instance", "profile/name", "theme/path"};

QString themesDir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes"; }

bool settingSyncable(const QString &k)
{
    for (const char *p : kPrefixes)
        if (k.startsWith(QLatin1String(p)))
            return true;
    for (const char *s : kKeys)
        if (k == QLatin1String(s))
            return true;
    return false;
}

QJsonValue encodeSetting(const QString &key, const QVariant &v)
{
    if (key == "theme/path" && v.toString().startsWith(themesDir() + '/'))
        return "@user/" + QFileInfo(v.toString()).fileName();
    return QJsonValue::fromVariant(v);
}

QVariant decodeSetting(const QString &key, const QJsonValue &v)
{
    if (key == "theme/path" && v.toString().startsWith("@user/"))
        return themesDir() + '/' + v.toString().mid(6);
    return v.toVariant();
}

bool safeFileName(const QString &name)
{
    return name.endsWith(".json") && !name.contains('/') && !name.contains('\\') && !name.startsWith('.');
}
}

bool LocalDocs::syncable(const QString &key)
{
    if (key.startsWith("set/"))
        return settingSyncable(key.mid(4));
    return key.startsWith("theme/") && safeFileName(key.mid(6));
}

QMap<QString, QJsonValue> LocalDocs::collect()
{
    QMap<QString, QJsonValue> out;
    QSettings s;
    for (const QString &k : s.allKeys())
        if (settingSyncable(k))
            out.insert("set/" + k, encodeSetting(k, s.value(k)));
    for (const QString &f : QDir(themesDir()).entryList({"*.json"}, QDir::Files))
        out.insert("theme/" + f, read("theme/" + f));
    return out;
}

QJsonValue LocalDocs::read(const QString &key)
{
    if (key.startsWith("set/")) {
        const QString k = key.mid(4);
        QSettings s;
        return s.contains(k) ? encodeSetting(k, s.value(k)) : QJsonValue(QJsonValue::Undefined);
    }
    QFile f(themesDir() + '/' + key.mid(6));
    if (!f.open(QIODevice::ReadOnly))
        return QJsonValue::Undefined;
    return QJsonDocument::fromJson(f.readAll()).object();
}

void LocalDocs::write(const QString &key, const QJsonValue &value, bool deleted)
{
    if (!syncable(key))   // never let a server write outside the allow-list
        return;
    if (key.startsWith("set/")) {
        const QString k = key.mid(4);
        if (deleted)
            QSettings().remove(k);
        else
            QSettings().setValue(k, decodeSetting(k, value));
        return;
    }
    const QString path = themesDir() + '/' + key.mid(6);
    if (deleted) {
        QFile::remove(path);
        return;
    }
    QDir().mkpath(themesDir());
    QSaveFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(value.toObject()).toJson());
        f.commit();
    }
}

QString LocalDocs::fingerprint(const QJsonValue &value)
{
    if (value.isUndefined())
        return {};
    const QByteArray bytes = QJsonDocument(QJsonObject{{"v", value}}).toJson(QJsonDocument::Compact);
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex());
}
