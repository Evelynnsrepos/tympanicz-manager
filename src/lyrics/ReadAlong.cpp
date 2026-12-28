// ReadAlong implementation: matching text files to audio files by name, loading one chapter's text, and following
// the player's position through it.
#include "ReadAlong.h"

#include "Lyrics.h"
#include "SpokenText.h"
#include "abs/AbsClient.h"
#include "downloads/DownloadManager.h"
#include "downloads/MadeBook.h"
#include "player/PlayerEngine.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSettings>
#include <algorithm>

ReadAlong::ReadAlong(AbsClient *abs, DownloadManager *downloads, PlayerEngine *speech, QObject *parent)
    : QObject(parent), m_abs(abs), m_downloads(downloads), m_speech(speech), m_shown(QSettings().value("readAlong/shown", false).toBool())
{
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, [this] {
        ++m_tries;
        look();
    });
    connect(speech, &PlayerEngine::itemChanged, this, &ReadAlong::findText);
    connect(speech, &PlayerEngine::positionChanged, this, &ReadAlong::follow);
    connect(abs, &AbsClient::onlineChanged, this, [this] {
        if (m_abs->online() && (!available() || m_lines.isEmpty()))
            look();
    });
}

bool ReadAlong::available() const
{
    return std::any_of(m_parts.cbegin(), m_parts.cend(), [](const Part &p) { return !p.text.isEmpty(); });
}

void ReadAlong::setShown(bool on)
{
    if (on == m_shown)
        return;
    m_shown = on;
    QSettings().setValue("readAlong/shown", on);
    emit shownChanged();
}

void ReadAlong::findText()
{
    const QString itemId = m_speech->loaded() ? m_speech->itemId() : QString();
    if (itemId == m_item && m_speech->chapters() == m_chapters)
        return;
    if (itemId != m_item)
        setParts({});
    m_item = itemId;
    m_tries = 0;
    look();
}

void ReadAlong::look()
{
    const QString itemId = m_item;
    m_retry.stop();
    m_chapters = m_speech->chapters();
    if (itemId.isEmpty() || !m_speech->episodeId().isEmpty())
        return;
    if (m_lines.isEmpty())
        m_part = -1;   // follow() loads it again

    const QString id = m_downloads->localId(itemId);
    if (id.startsWith("tts_"))
        MadeBook(m_downloads->rootPath() + '/' + id).addMissingText();
    QList<Part> parts;
    bool whole = true;
    for (const QVariant &v : m_downloads->localInfo(itemId).value("tracks").toList()) {
        const QVariantMap t = v.toMap();
        const QUrl url = t.value("url").toUrl();
        const QString file = url.isLocalFile() ? SpokenText::fileFor(url.toLocalFile()) : QString();
        const bool here = !file.isEmpty() && QFile::exists(file);
        whole = whole && here;
        parts.append({t.value("startOffset").toDouble(), t.value("duration").toDouble(), here ? file : QString(), here});
    }
    if (!parts.isEmpty())
        setParts(parts);
    if ((parts.isEmpty() || !whole) && !itemId.startsWith("tts_"))
        askServer(itemId);
}

// Waits longer each time, and not forever.
void ReadAlong::lookLater()
{
    if (m_tries < 6)
        m_retry.start(15000 << m_tries);
}

void ReadAlong::askServer(const QString &itemId)
{
    m_abs->getJson("/api/items/" + itemId + "?expanded=1", [this, itemId](const QJsonDocument &doc) {
        if (itemId != m_item)
            return;
        const QHash<QString, QString> texts = SpokenText::onServer(doc.object().toVariantMap());
        if (texts.isEmpty())
            return;
        QList<Part> parts;
        for (const QJsonValue &t : doc["media"]["tracks"].toArray())
            parts.append({t["startOffset"].toDouble(), t["duration"].toDouble(),
                          texts.value(SpokenText::fileFor(t["metadata"]["relPath"].toString())), false});
        setParts(parts);
        // The text of a chapter made just now gets there after its audio.
        if (std::any_of(parts.cbegin(), parts.cend(), [](const Part &p) { return p.text.isEmpty(); }))
            lookLater();
    }, [this, itemId](int, const QString &) {
        if (itemId == m_item)
            lookLater();
    });
}

void ReadAlong::setParts(const QList<Part> &parts)
{
    const bool before = available();
    const Part showing = m_parts.value(m_part);
    m_parts = parts;
    const Part now = m_parts.value(m_part);
    if (m_part >= 0 && (showing.text.isEmpty() || now.text != showing.text || now.length != showing.length))
        m_part = -1;   // else: the same text, don't blink
    if (before != available())
        emit availableChanged();
    follow();
}

void ReadAlong::follow()
{
    const double at = m_speech->position();
    int part = -1;
    for (int i = 0; i < m_parts.size() && m_parts[i].start <= at + 0.01; ++i)
        part = i;
    if (part != m_part || part < 0)
        load(part);
    const double inside = at - m_parts.value(part).start;
    const int line = int(std::upper_bound(m_times.cbegin(), m_times.cend(), inside + 0.05) - m_times.cbegin()) - 1;
    if (line != m_current) {
        m_current = line;
        emit currentChanged();
    }
}

void ReadAlong::load(int part)
{
    if (part < 0 && m_part < 0 && m_lines.isEmpty() && !m_loading)
        return;
    m_part = part;
    show({});
    const Part p = m_parts.value(part);
    if (p.text.isEmpty())
        return;
    if (p.here) {
        QFile f(p.text);
        if (f.open(QIODevice::ReadOnly))
            show(f.readAll());
        return;
    }
    m_loading = true;
    emit linesChanged();
    m_abs->freshToken([this, p] {
        QNetworkRequest req{QUrl(m_abs->mediaUrl(p.text))};
        req.setTransferTimeout(20000);
        QNetworkReply *reply = m_net.get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, p] {
            reply->deleteLater();
            if (m_parts.value(m_part).text != p.text)
                return;   // another chapter by now
            if (reply->error() == QNetworkReply::NoError) {
                show(reply->readAll());
                follow();
            } else {
                show({});
                lookLater();
            }
        });
    });
}

void ReadAlong::show(const QByteArray &lrc)
{
    m_lines.clear();
    m_times.clear();
    m_loading = false;
    m_estimated = lrc.startsWith(SpokenText::kEstimated);
    for (const QVariant &v : Lyrics::parseLrc(QString::fromUtf8(lrc))) {
        m_lines.append(v.toMap().value("text").toString());
        m_times.append(v.toMap().value("time").toDouble());
    }
    emit linesChanged();
    if (m_current != -1) {   // follow() finds the new one
        m_current = -1;
        emit currentChanged();
    }
}

void ReadAlong::seek(int line)
{
    if (line >= 0 && line < m_times.size())
        m_speech->seek(m_parts.value(m_part).start + m_times[line]);
}
