// MixImporter ("MixImport" in QML): brings playlists from a Spotify data file into the mixes, then
// looks each song up: first in the music server, then on YouTube through Invidious. One request at a
// time, so a public Invidious instance is not flooded. Songs it can't find stay in the list as wanted.
#pragma once

#include <QHash>
#include <QObject>
#include <QUrl>
#include <QVariantList>

class MixPlaylists;
class NavidromeSource;
class YouTubeSource;

class MixImporter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY fileChanged)   // of the opened file: [{name, count, added}]
    Q_PROPERTY(QString error READ error NOTIFY fileChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY progress)
    Q_PROPERTY(QString status READ status NOTIFY progress)

public:
    MixImporter(MixPlaylists *mixes, NavidromeSource *navidrome, YouTubeSource *youtube, QObject *parent = nullptr);
    ~MixImporter() override;

    QVariantList playlists() const;
    QString error() const { return m_error; }
    bool busy() const { return m_busy; }
    QString status() const { return m_status; }

    Q_INVOKABLE void open(const QUrl &file);
    Q_INVOKABLE void add(int index);         // one playlist of the opened file becomes a mix
    Q_INVOKABLE void addAll();
    Q_INVOKABLE void find(const QString &mixId);   // look up every song of the mix that is still wanted
    Q_INVOKABLE void stop();

signals:
    void fileChanged();
    void progress();

private:
    struct Want { QString mixId; QVariantMap song; };
    void next();
    void askLibrary(const Want &w, bool titleOnly);
    void askYouTube(const Want &w);
    void finish(const Want &w, const QVariantMap &found);
    void end(const QString &status);

    MixPlaylists *m_mixes;
    NavidromeSource *m_navidrome;
    YouTubeSource *m_youtube;
    QVariantList m_lists;              // PlaylistFile entries, with "added" once imported
    QList<Want> m_todo;
    QHash<QString, QVariantMap> m_matched;   // want id -> song: the same song in several playlists
    QString m_error, m_status;
    int m_done = 0, m_found = 0, m_run = 0, m_youtubeFails = 0;
    bool m_busy = false;
};
