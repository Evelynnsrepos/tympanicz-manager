// ItemActions: labels and icons for ActionRules' keys, and running the ones that need no screen.
#include "app/ItemActions.h"

#include "abs/AbsClient.h"
#include "app/ActionRules.h"
#include "app/AppContext.h"
#include "downloads/DownloadManager.h"

ItemActions::ItemActions(AppContext *app, DownloadManager *downloads, AbsClient *abs, QObject *parent)
    : QObject(parent), m_app(app), m_downloads(downloads), m_abs(abs)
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
        { "download", { tr("Download"), "download" } },
        { "removeDownload", { tr("Remove download"), "trash-2" } },
        { "goTo", { goTo, "user-round" } },
        { "details", { tr("Details"), "info" } },
    };
    QVariantList out;
    for (const QString &k : ActionRules::keysFor(item, m_abs->online(), m_downloads->isDownloaded(id, ep)))
        out << QVariantMap { { "key", k }, { "label", names[k].first }, { "icon", names[k].second } };
    return out;
}

bool ItemActions::run(const QString &key, const QVariantMap &item)
{
    const QString id = item.value("itemId").toString(), ep = item.value("episodeId").toString();
    const QString kind = ActionRules::kindOf(item);
    if (key == "play") {
        if (kind == "track" || kind == "youtube") m_app->playList({ item }, 0);
        else m_app->playItem(id, ep);
    } else if (key == "playNext") {
        m_app->playNext(item);
    } else if (key == "addToQueue") {
        m_app->addToQueue(item);
    } else if (key == "download") {
        if (kind == "track") m_app->downloadSongs({ item });
        else m_downloads->download(id, ep);
    } else if (key == "removeDownload") {
        m_downloads->remove(id, ep);
    } else {
        return false;   // opens something: the QML side routes it
    }
    return true;
}
