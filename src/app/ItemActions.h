// ItemActions: the one action set for any playable item (law A1, docs/ui/INPUT.md §7), exposed
// to QML as `Actions`. forItem() lists what an item can do right now (label, icon, in menu order);
// run() does the ones that need no screen (play, queue, download). The ones that open something
// (details, read, add to playlist, go to) return false and the QML ContextMenu routes them.
#pragma once

#include <QObject>
#include <QVariantList>

class AppContext;
class DownloadManager;
class AbsClient;
class NavidromeSource;
class OtherDevices;

class ItemActions : public QObject
{
    Q_OBJECT
public:
    ItemActions(AppContext *app, DownloadManager *downloads, AbsClient *abs, NavidromeSource *navidrome, QObject *parent = nullptr);

    void setOtherDevices(OtherDevices *others) { m_others = others; }   // offers "Play on <device>"

    // item: {itemId, episodeId?, title, author, ebook?}. Returns [{key, label, icon}].
    Q_INVOKABLE QVariantList forItem(const QVariantMap &item) const;
    Q_INVOKABLE bool run(const QString &key, const QVariantMap &item);

private:
    AppContext *m_app;
    DownloadManager *m_downloads;
    AbsClient *m_abs;
    NavidromeSource *m_navidrome;
    OtherDevices *m_others = nullptr;
};
