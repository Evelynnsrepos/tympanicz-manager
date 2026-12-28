// ItemActions: labels and icons for ActionRules' keys, and running the ones that need no screen.
#include "app/ItemActions.h"

#include "abs/AbsClient.h"
#include "app/ActionRules.h"
#include "app/AppContext.h"
#include "app/OtherDevices.h"
#include "downloads/DownloadManager.h"
#include "sources/NavidromeSource.h"

ItemActions::ItemActions(AppContext *app, DownloadManager *downloads, AbsClient *abs, NavidromeSource *navidrome, QObject *parent)
    : QObject(parent), m_app(app), m_downloads(downloads), m_abs(abs), m_navidrome(navidrome)
{
}

QVariantList ItemActions::forItem(const QVariantMap &item) const
{
    const QString id = item.value("itemId").toString(), ep = item.value("episodeId").toString();
    const QString kind = ActionRules::kindOf(item);
    const QString goTo = kind == "track" ? tr("Go to artist") : kind == "episode" ? tr("Go to show") : tr("Go to author");
    const QHash<QString, QPair<QString, QString>> names {
        { "play", { tr("Play"), "play" } },
        { "playNext", { tr("Play next"), "list-ordered" } },
        { "addToQueue", { tr("Add to queue"), "list-end" } },
        { "addToPlaylist", { tr("Add to playlist…"), "list-music" } },
        { "read", { tr("Read"), "book-open" } },
        { "like", { tr("Like"), "heart" } },
        { "unlike", { tr("Remove from liked songs"), "heart" } },
        { "download", { tr("Download"), "download" } },
        { "removeDownload", { tr("Remove download"), "trash-2" } },
        { "markPlayed", { kind == "episode" ? tr("Mark as played") : tr("Mark as finished"), "check" } },
        { "markUnplayed", { kind == "episode" ? tr("Mark as not played") : tr("Mark as not finished"), "undo-2" } },
        { "goTo", { goTo, "user-round" } },
        { "details", { tr("Details"), "info" } },
    };
    QVariantList out;
    for (const QString &k : ActionRules::keysFor(item, m_abs->online(), m_downloads->isDownloaded(id, ep), m_navidrome->isLiked(id), m_app->isFinished(id, ep)))
        out << QVariantMap { { "key", k }, { "label", names[k].first }, { "icon", names[k].second } };
    const QString there = m_others ? m_others->current().value("name").toString() : QString();
    if (!there.isEmpty() && OtherDevices::movable(id) && !out.isEmpty() && out.first().toMap().value("key") == "play")
        out.insert(1, QVariantMap { { "key", "playThere" }, { "label", tr("Play on %1").arg(there) }, { "icon", "monitor-speaker" } });
    return out;
}

bool ItemActions::run(const QString &key, const QVariantMap &item)
{
    const QString id = item.value("itemId").toString(), ep = item.value("episodeId").toString();
    const QString kind = ActionRules::kindOf(item);
    if (key == "play") {
        if (kind == "track" || kind == "youtube") m_app->playList({ item }, 0);
        else m_app->playItem(id, ep);
    } else if (key == "playThere") {
        m_others->playItem(id, ep);
    } else if (key == "playNext") {
        m_app->playNext(item);
    } else if (key == "addToQueue") {
        m_app->addToQueue(item);
    } else if (key == "download") {
        m_downloads->download(id, ep, item.value("title").toString());
    } else if (key == "like" || key == "unlike") {
        m_navidrome->setLiked(id, key == "like");
    } else if (key == "markPlayed" || key == "markUnplayed") {
        m_app->setFinished(item, key == "markPlayed");
    } else if (key == "removeDownload") {
        m_downloads->remove(id, ep);
    } else {
        return false;   // opens something: the QML side routes it
    }
    return true;
}
