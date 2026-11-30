// AppContext: builds every module, wires their signals together, and exposes them to QML
// (Abs, Library, Player, Downloads, Sync, Theme, App). Also owns "play this item", which
// chooses between a downloaded copy and a server playback session.
#pragma once

#include <QObject>

class QQmlContext;
class AbsClient;
class LibraryModel;
class PlayerEngine;
class DownloadManager;
class ProgressSync;
class ThemeEngine;

class AppContext : public QObject
{
    Q_OBJECT
public:
    explicit AppContext(QObject *parent = nullptr);
    void expose(QQmlContext *ctx);

    Q_INVOKABLE void playItem(const QString &itemId, const QString &episodeId = {});
    Q_INVOKABLE QString formatTime(double seconds) const;

private:
    void playFromSession(const QVariantMap &session);
    void useOfflineLibrary();

    AbsClient *m_abs;
    LibraryModel *m_library;
    PlayerEngine *m_player;
    DownloadManager *m_downloads;
    ProgressSync *m_sync;
    ThemeEngine *m_theme;
};
