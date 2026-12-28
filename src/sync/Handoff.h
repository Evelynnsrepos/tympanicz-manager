// Handoff: what each channel plays, where it is and its queue, written to <AppData>/queue/<channel>.json,
// which SyncClient carries to the user's other devices. There it is offered ("Continue … from <device>"),
// and a paused player on the same item moves along. Something that plays is never replaced. The same file
// is what "Continue where you left off" uses after a restart.
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <functional>

class ChannelMixer;
class PlaybackQueue;
class PlayerEngine;

class Handoff : public QObject
{
    Q_OBJECT
    // [{channel, itemId, episodeId, title, author, cover, position, at, device}], device empty: this one
    Q_PROPERTY(QVariantList offers READ offers NOTIFY offersChanged)

public:
    Handoff(ChannelMixer *mixer, PlaybackQueue *speech, PlaybackQueue *music, QObject *parent = nullptr);
    void setCoverLookup(std::function<QString(const QString &itemId)> f) { m_cover = std::move(f); }
    QString coverOf(const QString &itemId) const { return m_cover ? m_cover(itemId) : QString(); }

    QVariantList offers() const;
    Q_INVOKABLE void take(const QString &channel);      // its queue goes here, and it plays on
    Q_INVOKABLE void dismiss(const QString &channel);   // until something new happens there
    void applied(const QStringList &keys);              // SyncClient has written new files
    // The same with a state as in the file, fresh from the device that played it a moment ago (OtherDevices).
    void takeOver(const QString &channel, const QVariantMap &state);

signals:
    void offersChanged();
    void written();                                                     // worth syncing soon
    // Play this, from there. exact: also when the server knows another place of a book.
    void resume(const QVariantMap &entry, double position, bool exact);

private:
    struct Channel {
        QString name;
        PlayerEngine *engine = nullptr;
        PlaybackQueue *queue = nullptr;
        QVariantMap state;       // the file
        qint64 writtenAt = 0, dismissed = 0;
        QTimer *soon = nullptr;
    };
    void write(Channel &c, bool ended = false);   // ended: nothing left to go on with
    void read(Channel &c);
    void follow(Channel &c);
    bool busy(const Channel &c) const;

    Channel m_channels[2];
    QString m_device;
    bool m_taking = false;
    std::function<QString(const QString &)> m_cover;
};
