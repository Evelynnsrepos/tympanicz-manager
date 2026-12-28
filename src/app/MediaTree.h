// MediaTree: the libraries as a tree of menus for controllers that bring their own screen (Android Auto), and
// playing what is picked or asked for there. Menu ids: continue, books, music, downloads (the tabs), and below
// them kind + '\t' + id. What can be played has "play\t<item>\t<episode>\t<menu it is in>", so a song plays on
// with the rest of its list. Knows nothing of Android: AndroidMedia carries it there.
#pragma once

#include <QObject>
#include <QVariantList>
#include <functional>

class AbsClient;
class DownloadManager;
class Handoff;
class LibraryModel;
class MixPlaylists;
class NavidromeSource;
class OfflineMusic;

class MediaTree : public QObject
{
    Q_OBJECT
public:
    struct Sources {
        AbsClient *abs;
        LibraryModel *library;
        NavidromeSource *navidrome;
        MixPlaylists *mixes;
        OfflineMusic *offline;
        DownloadManager *downloads;
        Handoff *handoff;
    };
    explicit MediaTree(const Sources &from, QObject *parent = nullptr);

    // [{id, title, subtitle, cover, playable, progress (0..1, books and episodes only)}]; not ok: couldn't be asked
    using Answer = std::function<void(bool ok, const QVariantList &rows)>;
    void children(const QString &menu, Answer done);
    void play(const QString &id);
    void search(const QString &words);   // the best match plays; no words: go on with the last thing
    void playLast();

signals:
    void playItem(const QString &itemId, const QString &episodeId);
    void playList(const QVariantList &entries, int start);

private:
    void songs(const QString &menu, Answer done);   // queue entries of a song list
    void library(const QString &libraryId, Answer done);
    void episodes(const QString &itemId, Answer done);
    void inProgress(Answer done);
    QVariantList downloaded() const;
    QVariantMap item(const QVariantMap &absItem, const QString &menu) const;
    QVariantMap playable(const QVariantMap &entry, const QString &menu) const;
    void when(std::function<bool()> ready, std::function<void()> then);   // waits up to ten seconds

    Sources m_from;
};
