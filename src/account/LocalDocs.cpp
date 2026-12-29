// LocalDocs implementation. Document keys:
//   "set/<settings key>"   an allow-listed QSettings value
//   "theme/<file>.json"    a user theme file from <AppData>/themes
//   "mix/<file>.json"      a mixed playlist from <AppData>/mixes (MixPlaylists)
//   "queue/<channel>.json" what a channel plays, and its queue, from <AppData>/queue (Handoff)
//   "plays/<file>.json"    songs played, per device and month, from <AppData>/plays (PlayLog)
//   "login/<service>.json" a server login, encrypted by LoginVault, from <AppData>/logins
//   "maker/", "job/", "jobstate/", "makerpreset/", "madebook/", "bookfolder/", "bookwish/<id>.json"
//                          audiobooks made on another device, from <AppData>/making/<kind> (JobDocs)
// "theme/path" pointing into the user theme folder is stored as "@user/<file>" so it works on
// every OS.
#include "account/LocalDocs.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

namespace {
// Settings that follow the user between devices. Device-specific ones (downloads,
// tray, last library, queue, file paths) stay local.
const char *const kPrefixes[] = {"trims/", "rate/", "ebook/", "cleanup/"};
const char *const kKeys[] = {"player/skipBack", "player/skipForward", "player/songCrossfade",
                             "player/autoplay", "player/gapless", "player/evenLoudness",
                             "readAloud/speed", "youtube/instance", "profile/name", "theme/path",
                             "mixer/mode", "mixer/duck", "mixer/duckLevel"};
// Also, unless the user turned it off on this device.
const char *const kVolumes[] = {"mixer/volume/music", "mixer/volume/spoken"};

QString themesDir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes"; }

bool settingSyncable(const QString &k)
{
    for (const char *p : kPrefixes)
        if (k.startsWith(QLatin1String(p)))
            return true;
    for (const char *s : kKeys)
        if (k == QLatin1String(s))
            return true;
    for (const char *s : kVolumes)
        if (k == QLatin1String(s))
            return QSettings().value("app/syncVolume", true).toBool();
    return false;
}

QJsonValue encodeSetting(const QString &key, const QVariant &v)
{
    if (key == "theme/path" && v.toString().startsWith(themesDir() + '/'))
        return "@user/" + QFileInfo(v.toString()).fileName();
    // The settings file gives numbers and switches back as text after a restart, and an empty list as nothing.
    // Without one form for both, unchanged settings looked edited and went over the ones from other devices.
    if (!v.isValid())
        return QJsonArray();
    const QJsonValue json = QJsonValue::fromVariant(v);
    return json.isArray() || json.isObject() ? json : QJsonValue(v.toString());
}

QVariant decodeSetting(const QString &key, const QJsonValue &v)
{
    if (key == "theme/path" && v.toString().startsWith("@user/"))
        return themesDir() + '/' + v.toString().mid(6);
    return v.toVariant();
}

const QStringList kMaking{"maker", "job", "jobstate", "makerpreset", "madebook", "bookfolder", "bookwish"};

// Folder of a synced kind of file, by document prefix; empty for anything else.
QString folderOf(const QString &key)
{
    const QString kind = key.section('/', 0, 0);
    return kind == "theme" ? themesDir()
         : kMaking.contains(kind) ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/making/" + kind
         : kind == "login" ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/logins"
         : kind == "mix" || kind == "queue" || kind == "plays" ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + '/' + (kind == "mix" ? "mixes" : kind)
         : QString();
}

QString pathOf(const QString &key) { return folderOf(key) + '/' + key.section('/', 1); }

bool safeFileName(const QString &name)
{
    return name.endsWith(".json") && !name.contains('/') && !name.contains('\\') && !name.startsWith('.');
}
}

bool LocalDocs::syncable(const QString &key)
{
    if (key.startsWith("set/"))
        return settingSyncable(key.mid(4));
    return !folderOf(key).isEmpty() && safeFileName(key.section('/', 1));
}

QMap<QString, QJsonValue> LocalDocs::collect()
{
    QMap<QString, QJsonValue> out;
    QSettings s;
    for (const QString &k : s.allKeys())
        if (settingSyncable(k))
            out.insert("set/" + k, encodeSetting(k, s.value(k)));
    for (const QString &kind : QStringList{"theme", "mix", "queue", "plays", "login"} + kMaking)
        for (const QString &f : files(kind))
            out.insert(kind + '/' + f, read(kind + '/' + f));
    return out;
}

QStringList LocalDocs::files(const QString &kind) { return QDir(folderOf(kind + '/')).entryList({"*.json"}, QDir::Files); }

QJsonValue LocalDocs::read(const QString &key)
{
    if (key.startsWith("set/")) {
        const QString k = key.mid(4);
        QSettings s;
        return s.contains(k) ? encodeSetting(k, s.value(k)) : QJsonValue(QJsonValue::Undefined);
    }
    QFile f(pathOf(key));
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
    const QString path = pathOf(key);
    if (deleted) {
        QFile::remove(path);
        return;
    }
    QDir().mkpath(folderOf(key));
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
