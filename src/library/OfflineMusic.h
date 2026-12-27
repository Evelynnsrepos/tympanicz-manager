// OfflineMusic: music lists kept on this device: albums, playlists and the liked songs of the music server,
// and mixes. Looks regularly what is in them, downloads new songs, and removes the ones that left (unless
// another kept list has them, or they were downloaded on their own). Saved in <AppData>/offline.json, so
// the lists can be opened without the server.
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>

class DownloadManager;
class MixPlaylists;
class NavidromeSource;

class OfflineMusic : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList lists READ lists NOTIFY changed)   // [{kind, id, title, count, saved, cover}]
    Q_PROPERTY(int songCount READ songCount NOTIFY changed)    // every saved song, also those of no list

public:
    OfflineMusic(NavidromeSource *navidrome, MixPlaylists *mixes, DownloadManager *downloads, QObject *parent = nullptr);

    QVariantList lists() const;
    int songCount() const;
    // kind: album, playlist, liked (id empty), mix
    Q_INVOKABLE bool keeps(const QString &kind, const QString &id) const { return m_lists.contains(kind + '/' + id); }
    Q_INVOKABLE void keep(const QString &kind, const QString &id, const QString &title);
    Q_INVOKABLE void drop(const QString &kind, const QString &id);
    // Queue entries of a kept list that are here; kind "all": every saved song.
    Q_INVOKABLE QVariantList songs(const QString &kind, const QString &id = {}) const;
    Q_INVOKABLE void refresh();

signals:
    void changed();

private:
    void refreshList(const QString &key);
    void setSongs(const QString &key, const QVariantList &songs);
    void letGo(const QVariantList &songs);   // the ones no list has any more
    void save() const;

    NavidromeSource *m_navidrome;
    MixPlaylists *m_mixes;
    DownloadManager *m_downloads;
    QVariantMap m_lists;   // "kind/id" -> {title, songs: [{itemId, title, author, album, duration}]}
    QTimer m_soon, m_regular;
};
