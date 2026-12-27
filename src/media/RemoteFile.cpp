// RemoteFile implementation: what to fetch next, Range requests, writing pieces to disk, retries, and working
// out which bytes of an m4b or mp3 hold a stretch of time.
#include "RemoteFile.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>
#include <QtEndian>
#include <algorithm>
#include <cmath>

namespace {
constexpr qint64 kKb = 1024, kMb = 1024 * 1024;
}

RemoteFile::RemoteFile(const QString &path, QNetworkAccessManager *net, QObject *parent)
    : QObject(parent), m_path(path), m_net(net)
{
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &RemoteFile::pump);
    load();
}

RemoteFile::~RemoteFile()
{
    stopReply();
    saveHave();
}

void RemoteFile::load()
{
    if (QFileInfo::exists(m_path)) {
        m_size = QFileInfo(m_path).size();
        m_have.add(0, m_size);
        m_complete = true;
        return;
    }
    QFile f(m_path + ".have");
    if (!f.open(QIODevice::ReadOnly) || !QFileInfo::exists(m_path + ".part"))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    m_size = o.value("size").toInteger(-1);
    m_etag = o.value("etag").toString().toLatin1();
    m_have = ByteRanges::fromJson(o.value("have").toArray());
}

void RemoteFile::saveHave()
{
    if (m_complete || m_have.isEmpty())
        return;
    m_data.flush();   // the pieces first, then the note that they are there
    QSaveFile f(m_path + ".have");
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{{"size", m_size}, {"etag", QString::fromLatin1(m_etag)},
                                          {"have", m_have.toJson()}}).toJson(QJsonDocument::Compact));
        f.commit();
    }
    m_unsaved = 0;
}

bool RemoteFile::intact() const
{
    return m_complete ? QFileInfo::exists(m_path) : m_have.isEmpty() || QFileInfo::exists(m_path + ".part");
}

bool RemoteFile::openData()
{
    if (m_data.isOpen())
        return true;
    QDir().mkpath(QFileInfo(m_path).path());
    m_data.setFileName(m_complete ? m_path : m_path + ".part");
    return m_data.open(m_complete ? QIODevice::ReadOnly : QIODevice::ReadWrite);
}

bool RemoteFile::moveTo(const QString &path)
{
    if (path == m_path)
        return true;
    saveHave();
    m_data.close();
    QDir().mkpath(QFileInfo(path).path());
    for (const char *ext : {"", ".part", ".have"}) {
        if (!QFile::exists(m_path + ext))
            continue;
        QFile::remove(path + ext);
        if (!QFile::rename(m_path + ext, path + ext))
            return false;
    }
    m_path = path;
    return true;
}

void RemoteFile::setUrl(const QUrl &url)
{
    m_url = url;
    m_failed = false;
    if (!m_reply)
        QTimer::singleShot(0, this, &RemoteFile::pump);
}

// ---- goals ----

void RemoteFile::wantAll()
{
    m_goal = All;
    m_goalDone = false;
    m_failed = false;
    checkGoal();
    pump();
}

void RemoteFile::wantPart(double from, double to)
{
    m_goal = Part;
    m_goalDone = false;
    m_failed = false;
    m_partFrom = from;
    m_partTo = to;
    m_planned = false;
    m_wants.clear();
    checkGoal();
    pump();
}

void RemoteFile::stopWanting()
{
    m_goal = Nothing;
    m_wants.clear();
    if (m_reply && m_readers.isEmpty())
        stopReply();
    saveHave();
}

double RemoteFile::goalProgress() const
{
    if (m_complete || m_goalDone)
        return 1;
    if (m_goal == All)
        return m_size > 0 ? double(m_have.total()) / m_size : 0;
    qint64 want = 0, have = 0;
    for (const auto &w : m_wants) {
        want += w.second - w.first;
        have += m_have.within(w.first, w.second);
    }
    return m_planned && want > 0 ? double(have) / want : 0;
}

bool RemoteFile::needBytes(qint64 from, qint64 to)
{
    to = qMin(to, m_size);
    if (m_have.has(from, to))
        return true;
    m_wants = {{from, to}};
    return false;
}

// Works out the bytes of the part, reading a little of the file at a time: false while more of it is needed.
bool RemoteFile::planPart()
{
    if (m_planned)
        return true;
    if (m_size < 0) {
        m_wants = {{0, 64 * kKb}};
        return false;
    }
    if (!needBytes(0, 64 * kKb))
        return false;
    qint64 bodyFrom = 0, bodyTo = m_size;
    QList<QPair<qint64, qint64>> around{{0, 256 * kKb}, {m_size - 128 * kKb, m_size}};
    const QByteArray head = read(0, 16);
    if (head.mid(4, 4) == "ftyp") {
        // MP4/M4B: a list of boxes. "moov" is the index, needed whole, before or after the audio ("mdat").
        qint64 at = 0;
        for (int i = 0; i < 64 && at >= 0 && at + 8 <= m_size; ++i) {
            if (!needBytes(at, at + 16))
                return false;
            const QByteArray box = read(at, 16);
            qint64 length = qFromBigEndian<quint32>(box.constData());
            if (length == 1 && box.size() == 16)
                length = qint64(qFromBigEndian<quint64>(box.constData() + 8));
            if (length == 0)
                length = m_size - at;
            if (length < 8)
                break;   // damaged; the whole file is the best guess
            const QByteArray kind = box.mid(4, 4);
            if (kind == "moov")
                around.append({at, at + length});
            else if (kind == "mdat" && length > 16) {
                bodyFrom = at;
                bodyTo = at + length;
            }
            at += length;
        }
    } else if (head.startsWith("ID3")) {   // MP3: tags with the cover come first
        const auto b = [&](int i) { return qint64(head[i] & 0x7f); };
        bodyFrom = 10 + (b(6) << 21 | b(7) << 14 | b(8) << 7 | b(9));
        around.append({0, bodyFrom + 256 * kKb});
    }
    // shortcut: assumes an even bitrate, with a margin of 1% plus two minutes on both sides. Reading the
    // index's sample table would make it exact, should a book with a very uneven bitrate turn up.
    const double body = double(bodyTo - bodyFrom);
    const double margin = body * 0.01 + (m_duration > 0 ? body / m_duration * 120 : 2 * kMb);
    // FFmpeg reads through gaps of up to 8 MB in books with chapter titles instead of jumping over them, and
    // would wait there for a server that is away. So don't leave any.
    around.append(m_have.joined(qMax<qint64>(0, bodyFrom + qint64(body * m_partFrom - margin)),
                                bodyFrom + qint64(std::ceil(body * m_partTo + margin)), 8 * kMb));
    m_wants.clear();
    for (const auto &r : std::as_const(around))
        m_wants.append({qBound<qint64>(0, r.first, m_size), qBound<qint64>(0, r.second, m_size)});
    m_planned = true;
    return true;
}

void RemoteFile::checkGoal()
{
    if (m_goal == Nothing || m_goalDone)
        return;
    bool done = m_complete;
    if (!done && m_goal == Part && planPart())
        done = std::all_of(m_wants.cbegin(), m_wants.cend(), [this](const auto &w) { return m_have.has(w.first, w.second); });
    if (!done)
        return;
    m_goalDone = true;
    saveHave();
    emit goalReached();
}

// ---- readers ----

void RemoteFile::setReader(int id, qint64 pos)
{
    if (!m_readers.contains(id))
        m_failed = false;   // someone new asks: worth another try
    m_readers.insert(id, pos);
    pump();
}

void RemoteFile::removeReader(int id)
{
    if (!m_readers.remove(id))
        return;
    if (m_readers.isEmpty() && m_goal == Nothing) {
        stopReply();
        saveHave();
    }
}

QByteArray RemoteFile::read(qint64 pos, qint64 max)
{
    max = qMin(max, available(pos));
    if (max <= 0 || !openData() || !m_data.seek(pos))
        return {};
    return m_data.read(max);
}

qint64 RemoteFile::aheadBytes() const
{
    if (m_size > 0 && m_duration > 0)
        return qMax<qint64>(kMb, qint64(double(m_size) / m_duration * m_ahead));
    return 4 * kMb;
}

// ---- fetching ----

QPair<qint64, qint64> RemoteFile::nextGap(bool *urgent) const
{
    *urgent = false;
    const qint64 end = m_size >= 0 ? m_size : m_have.total() + (qint64(1) << 40);
    qint64 aheadFrom = -1;
    for (const qint64 pos : m_readers) {
        const qint64 there = m_have.end(pos);
        if (there >= end)
            continue;
        if (there - pos < qMax(256 * kKb, qint64(double(aheadBytes()) / qMax(1.0, m_ahead) * 10))) {   // about to run dry
            *urgent = true;
            return m_have.gap(there, qMin(end, pos + aheadBytes()));
        }
        // Refill in long stretches, not a bit at a time. A request that is already going keeps going.
        if (there - pos < aheadBytes() / 2 && aheadFrom < 0)
            aheadFrom = pos;
    }
    if (aheadFrom >= 0)
        return m_have.gap(m_have.end(aheadFrom), qMin(end, aheadFrom + aheadBytes()));
    if (m_goal == All && !m_goalDone)
        return m_have.gap(0, end);
    if (m_goal == Part && !m_goalDone)
        for (const auto &w : m_wants)
            if (!m_have.has(w.first, w.second))
                return m_have.gap(w.first, w.second);
    return {0, 0};
}

void RemoteFile::pump()
{
    if (m_complete || m_ended || m_failed || m_url.isEmpty())
        return;
    if (m_goal == Part && !m_goalDone)
        planPart();
    bool urgent = false;
    const auto gap = nextGap(&urgent);
    if (gap.first >= gap.second)
        return;
    if (m_reply) {
        // On its way there already, or nothing that can't wait for the running request.
        const bool coming = m_pos <= gap.first && gap.first - m_pos < 512 * kKb && (m_end < 0 || m_end > gap.first);
        if (!urgent || coming || !m_checked)
            return;
        stopReply();
    }
    if (m_retry.isActive())
        return;
    start(gap.first, gap.second);
}

void RemoteFile::start(qint64 from, qint64 to)
{
    m_pos = from;
    m_end = to;
    m_checked = false;
    QNetworkRequest req(m_url);
    req.setTransferTimeout(30000);   // nothing arriving for that long
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setRawHeader("Accept-Encoding", "identity");   // ranges are of the file itself
    // An open end for "the rest": servers that only send whole files are fine with that too.
    const bool rest = m_size >= 0 ? to >= m_size : to - from > (qint64(1) << 39);
    req.setRawHeader("Range", "bytes=" + QByteArray::number(from) + '-' + (rest ? QByteArray() : QByteArray::number(to - 1)));
    if (rest)
        m_end = m_size;
    m_reply = m_net->get(req);
    m_reply->setReadBufferSize(2 * kMb);
    connect(m_reply, &QNetworkReply::readyRead, this, &RemoteFile::onData);
    connect(m_reply, &QNetworkReply::finished, this, &RemoteFile::onFinished);
}

void RemoteFile::stopReply()
{
    if (!m_reply)
        return;
    m_reply->disconnect(this);
    m_reply->abort();
    m_reply->deleteLater();
    m_reply = nullptr;
}

void RemoteFile::onHeaders()
{
    m_checked = true;
    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    qint64 size = -1;
    if (status == 206) {   // "bytes 0-99/1234"
        const QByteArray range = m_reply->rawHeader("Content-Range");
        size = range.mid(range.indexOf('/') + 1).toLongLong();
        m_pos = range.mid(6, range.indexOf('-') - 6).trimmed().toLongLong();
    } else {   // the whole file, whatever was asked for
        m_pos = 0;
        m_end = -1;
        const QVariant length = m_reply->header(QNetworkRequest::ContentLengthHeader);
        size = length.isValid() ? length.toLongLong() : -1;
    }
    const QByteArray etag = m_reply->rawHeader("ETag");
    if (!m_have.isEmpty() && ((m_size >= 0 && size >= 0 && size != m_size) || (!m_etag.isEmpty() && !etag.isEmpty() && etag != m_etag))) {
        m_have.clear();   // another file now: the old pieces don't fit
        m_planned = false;
        m_wants.clear();
    }
    m_etag = etag;
    if (size > 0)
        m_size = size;
}

void RemoteFile::onData()
{
    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 200 && status != 206)
        return;   // the text of an error
    if (!m_checked)
        onHeaders();
    const QByteArray data = m_reply->readAll();
    if (data.isEmpty())
        return;
    if (!openData() || !m_data.seek(m_pos) || m_data.write(data) != data.size() || !m_data.flush()) {
        giveUp(-1, m_data.errorString());
        return;
    }
    m_have.add(m_pos, m_pos + data.size());
    m_pos += data.size();
    m_tries = m_refused = 0;
    m_unsaved += data.size();
    if (m_unsaved > 4 * kMb)
        saveHave();
    if (m_size >= 0 && m_have.has(0, m_size))
        finishFile();
    checkGoal();
    emit advanced();
    if (m_reply && m_checked && m_end >= 0 && m_have.has(m_pos, m_end) && m_pos < m_end) {   // the rest is here already
        stopReply();
        saveHave();
    }
    pump();
}

void RemoteFile::onFinished()
{
    if (!m_reply)
        return;
    const auto error = m_reply->error();
    if (error == QNetworkReply::NoError) {
        onData();
        if (!m_reply)
            return;
    }
    QNetworkReply *r = m_reply;
    m_reply = nullptr;
    r->deleteLater();
    const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (error == QNetworkReply::NoError) {
        if (m_size < 0 && status == 200) {   // a stream without a length: this was all of it
            m_size = m_pos;
            m_ended = true;
            if (m_have.has(0, m_size))
                finishFile();
        }
        if (!m_complete)
            saveHave();
        for (const qint64 pos : std::as_const(m_readers))
            if (m_size >= 0 && m_have.has(pos, m_size))
                emit aheadDone();
        checkGoal();
        emit advanced();
        pump();
        return;
    }
    if (m_complete)
        return;
    saveHave();
    const QString why = r->errorString();
    if ((status == 401 || status == 403) && ++m_refused < 3)
        emit urlNeeded();   // setUrl() goes on
    else if (status >= 400 && status < 500 && status != 408 && status != 429)
        giveUp(status, why);
    else
        later(why);
}

void RemoteFile::retryNow()
{
    if (!m_retry.isActive())
        return;
    m_retry.stop();
    pump();
}

void RemoteFile::later(const QString &message)
{
    ++m_tries;
    m_retry.start(m_tries < 5 ? 500 << m_tries : 15000);
    emit trouble(m_tries, message);
}

void RemoteFile::giveUp(int status, const QString &message)
{
    stopReply();
    m_failed = true;
    emit failed(status, message);
}

void RemoteFile::finishFile()
{
    if (m_complete)
        return;
    stopReply();
    m_retry.stop();
    m_data.close();   // Windows can't rename an open file
    QFile::remove(m_path);
    if (!QFile::rename(m_path + ".part", m_path)) {
        giveUp(-1, tr("Cannot write %1").arg(m_path));
        return;
    }
    QFile::remove(m_path + ".have");
    m_complete = true;
    if (!m_readers.isEmpty())
        emit aheadDone();
}
