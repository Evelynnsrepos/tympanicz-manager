// PlaybackQueue: what plays next on one channel. Holds items/episodes in order, a cursor, shuffle
// and repeat (off | all | one). AppContext keeps one per channel (Speech, Music) and asks it for the
// next entry when that channel's item finishes.
#pragma once

#include <QObject>
#include <QVariantList>

class PlaybackQueue : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)   // [{itemId, episodeId, title, author, auto?}] in play order
    Q_PROPERTY(int index READ index NOTIFY changed)                // position of the current entry, -1 if none
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY changed)
    Q_PROPERTY(QString repeat READ repeat WRITE setRepeat NOTIFY changed)

public:
    // `key` is the QSettings group it is saved under ("queue" for speech, "musicQueue" for music).
    explicit PlaybackQueue(const QString &key = "queue", QObject *parent = nullptr);

    QVariantList entries() const;
    int index() const { return m_removed ? -1 : m_pos; }
    bool shuffle() const { return m_shuffle; }
    void setShuffle(bool on);
    QString repeat() const { return m_repeat; }
    void setRepeat(const QString &mode);

    // Replace the queue and start at `start` (index into list).
    Q_INVOKABLE void setList(const QVariantList &list, int start = 0);
    Q_INVOKABLE void add(const QVariantMap &entry);        // to the end, before songs autoplay added
    void addAuto(const QVariantList &entries);             // songs nobody chose (Autoplay); marked "auto"
    void dropAuto();                                       // takes those that did not play yet out again
    Q_INVOKABLE void playNext(const QVariantMap &entry);   // right after the current one
    Q_INVOKABLE void removeAt(int position);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariantMap jumpTo(int position);          // returns the entry to play
    Q_INVOKABLE void cycleRepeat();                        // off -> all -> one -> off

    QVariantMap current() const;
    QVariantMap upcoming() const;   // the entry after it, or empty
    // The entry before or after this one is from the same album: it is played as an album.
    bool inAlbum(const QString &itemId) const;
    bool hasNext() const;   // whether next(true) brings another entry
    // Called when the current entry finished (auto=true) or the user pressed next/previous.
    // Returns the entry to play, or an empty map to stop.
    QVariantMap next(bool automatic);
    QVariantMap previous();
    // The queue for another device: {items, index, shuffle, repeat}, without covers (their addresses carry logins).
    QVariantMap state() const;
    void restore(const QVariantMap &state);
    // Keep the cursor in sync when something is played directly (not from the queue).
    void markPlaying(const QString &itemId, const QString &episodeId);

signals:
    void changed();

private:
    static QVariantMap plain(const QVariantMap &entry);   // what may be saved of an entry
    int firstUpcoming() const { return m_removed ? m_pos : m_pos + 1; }
    void reshuffle();
    void save() const;

    QVariantList m_items;   // insertion order
    QList<int> m_order;     // play order: indices into m_items
    int m_pos = -1;         // index into m_order
    bool m_removed = false; // the current entry was taken out while playing; m_pos is the one after it
    bool m_shuffle = false;
    QString m_repeat = "off";
    QString m_key;
};
