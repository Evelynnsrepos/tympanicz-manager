// MixPlaylists: the user's own mixed playlists ("Mixes" in QML): songs from the music server ("nd:")
// and YouTube through Invidious ("yt:") in one list. One JSON file each in <AppData>/mixes, synced by
// LocalDocs. Imported songs that are not matched yet have "want:" ids; MixImporter fills them in.
#pragma once

#include <QObject>
#include <QVariantList>
#include <functional>

class MixPlaylists : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY changed)   // [{id, name, count, wanted, cover}]

public:
    explicit MixPlaylists(QObject *parent = nullptr);
    ~MixPlaylists() override;   // saves what an import has found so far

    // Covers are looked up, never stored: music server links carry the login token.
    void setCoverLookup(std::function<QString(const QString &itemId)> f) { m_cover = std::move(f); }
    static bool accepts(const QString &itemId) { return itemId.startsWith("nd:") || itemId.startsWith("yt:"); }
    static QString wantId(const QVariantMap &song);

    QVariantList playlists() const;
    Q_INVOKABLE QVariantList songs(const QString &id) const;   // queue entries plus cover and wanted
    Q_INVOKABLE QString create(const QString &name, const QVariantList &songs = {});
    Q_INVOKABLE void rename(const QString &id, const QString &name);
    Q_INVOKABLE QVariantMap remove(const QString &id);         // returns what restore() needs for Undo
    Q_INVOKABLE void restore(const QVariantMap &removed);
    // At `position`, or at the end. False when the song is already in the list or can't be in one.
    Q_INVOKABLE bool add(const QString &id, const QVariantMap &song, int position = -1);
    Q_INVOKABLE void removeAt(const QString &id, int position);
    Q_INVOKABLE void move(const QString &id, int from, int to);

    // For MixImporter: put a found song in place of a wanted one. Kept in memory until flush().
    void settle(const QString &id, const QString &wantId, const QVariantMap &song);
    void flush();
    void reload();   // after sync wrote the files

signals:
    void changed();
    void saveFailed(const QString &name);

private:
    struct Mix { QString id, name; qint64 created = 0; QVariantList songs; };
    Mix *find(const QString &id);
    const Mix *find(const QString &id) const { return const_cast<MixPlaylists *>(this)->find(id); }
    void save(const Mix &m);

    QList<Mix> m_mixes;   // oldest first
    QStringList m_unsaved;
    std::function<QString(const QString &)> m_cover;
};
