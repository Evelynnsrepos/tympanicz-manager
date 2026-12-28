// SetupBundle implementation. Only settings on an allow-list are sent, and only those are taken.
#include "transfer/SetupBundle.h"
#include "abs/AbsClient.h"
#include "account/LocalDocs.h"
#include "account/SyncClient.h"
#include "sources/FetchClient.h"
#include "sources/NavidromeSource.h"

#include <QSet>
#include <QSettings>
#include <QUrl>

namespace {
// Not synced between devices, because each may want its own, but a good start for a new one.
bool startsWithThese(const QString &key)
{
    static const QSet<QString> keys{"library/last", "shelf/enabled", "shelf/library", "readAlong/shown", "downloads/autoDelete",
                                    "downloads/keepAheadMinutes", "ui/reduceMotion", "ui/flashes"};
    return keys.contains(key) || key.startsWith("adding/library/");
}

// Queues belong to what plays right now, the others to audiobooks being made between linked devices.
bool goesAlong(const QString &doc)
{
    static const QSet<QString> kinds{"set", "theme", "mix", "plays"};
    return kinds.contains(doc.section('/', 0, 0)) && LocalDocs::syncable(doc);
}

QString idOf(const char *kind, const QJsonObject &login)
{
    return QString("%1:%2|%3").arg(QLatin1String(kind), login.value("server").toString(), login.value("username").toString());
}

QJsonObject reachable(QJsonObject login, const QString &from)
{
    QUrl url(login.value("server").toString());
    if (!from.isEmpty() && (url.host() == "localhost" || url.host() == "::1" || url.host().startsWith("127."))) {
        url.setHost(from);
        login.insert("server", url.toString());
    }
    return login;
}
}

SetupBundle::SetupBundle(AbsClient *abs, NavidromeSource *music, FetchClient *fetch, SyncClient *sync, QObject *parent)
    : QObject(parent), m_abs(abs), m_music(music), m_fetch(fetch), m_sync(sync) {}

QJsonArray SetupBundle::have() const
{
    QJsonArray out;
    if (m_abs->loggedIn())
        out.append(idOf("abs", {{"server", m_abs->serverUrl()}, {"username", m_abs->username()}}));
    if (m_sync->linked())
        out.append(idOf("sync", {{"server", m_sync->server()}, {"username", m_sync->username()}}));
    return out;
}

void SetupBundle::collect(const QString &device, const QJsonArray &has, std::function<void(const QJsonObject &)> done)
{
    QJsonObject docs, settings;
    const QMap<QString, QJsonValue> all = LocalDocs::collect();
    for (auto it = all.cbegin(); it != all.cend(); ++it)
        if (goesAlong(it.key()))
            docs.insert(it.key(), it.value());
    const QSettings s;
    for (const QString &k : s.allKeys())
        if (startsWithThese(k))
            settings.insert(k, QJsonValue::fromVariant(s.value(k)));
    QJsonArray others;   // shortcut: only the Audiobookshelf account in use goes along, the rest when someone uses several
    for (const QVariant &v : m_abs->accounts())
        if (const QVariantMap a = v.toMap(); !a.value("current").toBool())
            others.append(a.value("username").toString() + " @ " + a.value("server").toString());

    QJsonObject bundle{{"docs", docs}, {"settings", settings}, {"others", others}};
    if (m_music->signedIn())
        bundle.insert("music", m_music->login());
    if (m_fetch->configured())
        bundle.insert("fetch", QJsonObject{{"server", m_fetch->serverUrl()}, {"token", m_fetch->token()}});

    const auto withSync = [this, has, done](QJsonObject bundle) {
        if (has.contains(idOf("sync", {{"server", m_sync->server()}, {"username", m_sync->username()}})))
            return done(bundle);
        m_sync->newDeviceLogin([bundle, done](const QJsonObject &login) mutable {
            if (!login.isEmpty())
                bundle.insert("sync", login);
            done(bundle);
        });
    };
    if (has.contains(idOf("abs", {{"server", m_abs->serverUrl()}, {"username", m_abs->username()}})))
        return withSync(bundle);
    m_abs->newDeviceLogin(device, [bundle, withSync](const QJsonObject &login) mutable {
        if (!login.isEmpty())
            bundle.insert("abs", login);
        withSync(bundle);
    });
}

QJsonObject SetupBundle::apply(const QJsonObject &bundle, const QString &from)
{
    QStringList written;
    const QJsonObject docs = bundle.value("docs").toObject(), settings = bundle.value("settings").toObject();
    for (auto it = docs.begin(); it != docs.end(); ++it)
        if (goesAlong(it.key())) {
            LocalDocs::write(it.key(), it.value(), false);
            written.append(it.key());
        }
    QSettings s;
    for (auto it = settings.begin(); it != settings.end(); ++it)
        if (startsWithThese(it.key()))
            s.setValue(it.key(), it.value().toVariant());
    emit applied(written);

    QJsonArray got, todo;
    const QJsonObject abs = reachable(bundle.value("abs").toObject(), from), music = reachable(bundle.value("music").toObject(), from),
                      fetch = reachable(bundle.value("fetch").toObject(), from), sync = reachable(bundle.value("sync").toObject(), from);
    if (!abs.value("token").toString().isEmpty()) {
        m_abs->useLogin(abs.value("server").toString(), abs.value("username").toString(), abs.value("token").toString());
        got.append("Audiobookshelf");
    } else if (!abs.isEmpty()) {
        if (!m_abs->loggedIn())   // fills in the sign-in page
            m_abs->useLogin(abs.value("server").toString(), abs.value("username").toString(), {});
        todo.append(tr("Audiobookshelf: type the password of %1 once. Its server didn't give out a login, which it only does for administrators and while it can be reached.")
                        .arg(abs.value("username").toString()));
    }
    if (!music.isEmpty()) {
        m_music->useLogin(music);
        got.append(tr("Music server"));
    }
    if (!fetch.isEmpty()) {
        m_fetch->configure(fetch.value("server").toString(), fetch.value("token").toString());
        got.append(tr("Get music"));
    }
    if (!sync.value("token").toString().isEmpty()) {
        m_sync->useLogin(sync);
        got.append(tr("Sync server"));
    } else if (!sync.isEmpty()) {
        todo.append(tr("Sync server: sign in once under Settings > Account & data. The server couldn't be reached, or needs an update to give out logins."));
    }
    for (const QJsonValue &v : bundle.value("others").toArray())
        todo.append(tr("Your other Audiobookshelf account, %1: sign in once under Settings > Connections.").arg(v.toString()));
    got.append(tr("Settings and themes"));
    return {{"got", got}, {"todo", todo}};
}
