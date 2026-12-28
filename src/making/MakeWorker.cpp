// MakeWorker implementation.
#include "MakeWorker.h"

#include "JobDocs.h"
#include "abs/AbsClient.h"
#include "account/SyncClient.h"
#include "core/Device.h"
#include "downloads/DownloadManager.h"
#include "downloads/MadeBook.h"
#include "ebook/AudiobookMaker.h"
#include "ebook/Read4USetup.h"
#include "ebook/ShelfUploader.h"

#include <QDateTime>
#include <QSettings>

namespace {
constexpr qint64 kInTouch = 150000;     // less than what MakeRequests waits before the server takes over
constexpr qint64 kHello = 55000, kFollow = 55000, kVoices = 600000;
constexpr double kAhead = 3600;         // seconds of audio ahead of the listener, like server/read4u
qint64 now() { return QDateTime::currentMSecsSinceEpoch(); }
QString bookOf(const QVariantMap &wish) { return "tts_" + wish.value("itemId").toString(); }
}

MakeWorker::MakeWorker(SyncClient *sync, AbsClient *abs, AudiobookMaker *maker, DownloadManager *downloads, ShelfUploader *shelf,
                       Read4USetup *r4u, QObject *parent)
    : QObject(parent), m_sync(sync), m_abs(abs), m_maker(maker), m_downloads(downloads), m_shelf(shelf), m_r4u(r4u), m_me(Device::id())
{
    m_enabled = QSettings().value("making/forOthers", false).toBool();
    m_tick.setInterval(15000);
    connect(&m_tick, &QTimer::timeout, this, &MakeWorker::tick);
    m_tick.start();
    connect(sync, &SyncClient::synced, this, &MakeWorker::tick);
    connect(maker, &AudiobookMaker::bookChanged, this, &MakeWorker::tick, Qt::QueuedConnection);
    connect(maker, &AudiobookMaker::failed, this, [this](const QString &book, const QString &why) {
        for (const QString &job : JobDocs::ids(JobDocs::State)) {
            const QVariantMap state = JobDocs::read(JobDocs::State, job);
            if (state.value("device") == m_me && bookOf(JobDocs::read(JobDocs::Job, job)) == book && state.value("state") != "done")
                report(job, {{"state", "failed"}, {"why", why}});
        }
    });
    connect(maker, &AudiobookMaker::paused, this, [this](const QString &book) {
        for (const QString &job : JobDocs::ids(JobDocs::State)) {
            QVariantMap state = JobDocs::read(JobDocs::State, job);
            const QVariantMap wish = JobDocs::read(JobDocs::Job, job);
            if (state.value("device") != m_me || bookOf(wish) != book || state.value("state") == "done" || state.value("state") == "failed")
                continue;
            state.insert({{"state", "paused"}, {"here", true}, {"go", wish.value("go").toString()}});
            report(job, state);
        }
    });
    connect(r4u, &Read4USetup::changed, this, [this] {
        if (m_enabled && m_sync->linked())
            sayHello();   // new voices
    });
    maker->setInOrder([this](const QString &book) {
        for (const QString &job : JobDocs::ids(JobDocs::State)) {
            const QVariantMap state = JobDocs::read(JobDocs::State, job);
            if (state.value("device") == m_me && state.value("state") != "failed" && bookOf(JobDocs::read(JobDocs::Job, job)) == book)
                return true;
        }
        return false;
    });
    // A chapter that was finished just before this computer went to sleep must not go up after the server made it too.
    shelf->setMayUpload([this](const QString &book) {
        for (const QString &job : JobDocs::ids(JobDocs::State))
            if (JobDocs::read(JobDocs::State, job).value("device") == m_me && bookOf(JobDocs::read(JobDocs::Job, job)) == book)
                return inTouch();
        return true;
    });
}

void MakeWorker::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    QSettings().setValue("making/forOthers", on);
    m_helloAt = 0;
    if (!on)
        JobDocs::remove(JobDocs::Maker, m_me);
    tick();
    m_sync->syncSoon();
    emit enabledChanged();
}

bool MakeWorker::inTouch() const { return m_sync->linked() && now() - m_sync->lastSyncAt() < kInTouch; }
QVariantMap MakeWorker::metaOf(const QString &book) const { return MadeBook(m_downloads->rootPath() + '/' + book).meta(); }

void MakeWorker::sayHello()
{
    QVariantMap known = JobDocs::read(JobDocs::Maker, m_me);
    const qint64 before = known.take("at").toLongLong();
    QVariantMap hello = m_r4u->ready() ? m_r4u->bookVoices() : known;   // the other devices choose from them
    hello.insert("name", Device::name());
    // Through JSON and back, so that lists compare the same.
    const bool same = QJsonObject::fromVariantMap(hello) == QJsonObject::fromVariantMap(known);
    if (now() - m_helloAt < kHello && same)
        return;
    m_helloAt = now();
    if (now() - m_voicesAt > kVoices) {
        m_voicesAt = now();
        m_r4u->refresh();
    }
    hello.insert("at", m_helloAt);
    JobDocs::write(JobDocs::Maker, m_me, hello);
    if (!same || m_helloAt - before > 2 * kHello)   // back on: somebody may be waiting
        m_sync->syncSoon();
}

void MakeWorker::takePresets()
{
    if (!m_r4u->ready())
        return;   // sayHello asks it; until then they wait
    for (const QString &id : JobDocs::ids(JobDocs::Preset)) {
        const QVariantMap wish = JobDocs::read(JobDocs::Preset, id);
        if (wish.value("maker") != m_me)
            continue;
        if (wish.value("remove").toBool())
            m_r4u->removePreset(wish.value("name").toString());
        else
            m_r4u->savePreset(wish);
        JobDocs::remove(JobDocs::Preset, id);   // also one that makes no sense
    }
}

void MakeWorker::tick()
{
    if (m_enabled && m_sync->linked()) {
        sayHello();
        takePresets();
    }
    QStringList mine;
    if (m_enabled)
        for (const QString &job : JobDocs::ids(JobDocs::Job)) {
            const QVariantMap wish = JobDocs::read(JobDocs::Job, job);
            if (wish.value("where") == "pc" && wish.value("maker") == m_me)
                mine.append(job);
        }
    for (const QString &job : JobDocs::ids(JobDocs::State))
        if (!mine.contains(job) && JobDocs::read(JobDocs::State, job).value("device") == m_me)
            letGo(job);
    bool working = false;
    for (const QString &job : std::as_const(mine)) {
        const QVariantMap wish = JobDocs::read(JobDocs::Job, job);
        const QString state = JobDocs::read(JobDocs::State, job).value("state").toString();
        if (state == "failed" || state == "done")
            continue;
        if (!inTouch()) {   // asleep or offline for a while: first hear whether the book is still ours
            if (m_maker->current() == bookOf(wish))
                m_maker->stop(bookOf(wish));
            continue;
        }
        work(job, wish);
        working = true;
    }
    m_sync->setFast("worker", working);
}

QString MakeWorker::voiceFor(const QVariantMap &wish) const
{
    const QString voice = wish.value("voice").toString();
    return m_r4u->choices().contains(voice) ? voice : QString();
}

// Paused at this computer: until somebody goes on here, or on the device that asked (that changes `go`).
bool MakeWorker::pausedHere(const QString &job, const QVariantMap &wish) const
{
    const QVariantMap state = JobDocs::read(JobDocs::State, job);
    return state.value("state") == "paused" && state.value("here").toBool() && state.value("go").toString() == wish.value("go").toString()
        && !m_maker->queue().contains(bookOf(wish));
}

void MakeWorker::work(const QString &job, const QVariantMap &wish)
{
    const QString book = bookOf(wish), itemId = wish.value("itemId").toString();
    if (itemId.isEmpty() || itemId.contains('/') || itemId.contains('.') || itemId.contains('?')) {
        report(job, {{"state", "failed"}, {"why", tr("The request makes no sense")}});
        return;
    }
    if (!m_abs->loggedIn() || !m_shelf->enabled()) {
        report(job, {{"state", "failed"}, {"why", tr("It is not set to put its audiobooks on Audiobookshelf")}});
        return;
    }
    const QVariantMap before = JobDocs::read(JobDocs::State, job);
    if (pausedHere(job, wish))
        return;
    if (wish.value("paused").toBool()) {
        m_maker->stop(book);
        QVariantMap state = before;
        state.insert({{"state", "paused"}, {"here", false}});
        report(job, state);
        return;
    }
    if (m_maker->waits() && m_maker->current() == book) {   // paused in Read4U: the same to the one who asked
        if (!before.value("here").toBool() || before.value("go").toString() == wish.value("go").toString()) {
            QVariantMap state = before;
            state.insert({{"state", "paused"}, {"here", true}, {"go", wish.value("go").toString()}});
            report(job, state);
            return;
        }
        m_r4u->resumeBooks();
    }
    const QVariantMap meta = metaOf(book);
    // Only when they choose another one: somebody here may have changed it since.
    if (!meta.isEmpty() && m_r4u->ready() && wish.value("voice").toString() != before.value("voice").toString()) {
        m_maker->setVoice(book, voiceFor(wish));
        QVariantMap state = before;
        state.insert("voice", wish.value("voice"));
        report(job, state);
    }
    if (!meta.isEmpty() && before.value("state") == "paused")
        m_maker->goOn(book);
    if (meta.isEmpty()) {
        const bool now = m_maker->current() == book;
        if (!m_maker->busy()) {
            report(job, {{"state", "making"}, {"voice", m_r4u->ready() ? wish.value("voice").toString() : QString()}});
            m_maker->makeForOther(itemId, wish.value("title").toString(), wish.value("format").toString(), voiceFor(wish));
        } else {
            report(job, {{"state", now ? "making" : "queued"}, {"progress", now ? qRound(m_maker->progress() * 20) / 20.0 : 0}});
        }
        return;
    }
    const QVariantMap shelf = meta.value("shelf").toMap();
    // Chapters that were skipped here come first: the server, should it take over, goes on after the last one.
    const bool gaps = !meta.value("skipped").toList().isEmpty();
    const QString serverId = gaps ? QString() : shelf.value("serverId").toString();
    const int first = qMax(meta.value("firstPart").toInt(), gaps ? meta.value("nextChapter").toInt() : 0);
    if (serverId.isEmpty() && MadeBook::missing(meta).value(0, first) < first)
        m_maker->makeUpTo(book, first);   // also after it was stopped halfway
    const int files = int(shelf.value("files").toStringList().size());
    const bool delivered = !serverId.isEmpty() && files == meta.value("tracks").toList().size();
    if (shelf.value("deleted").toBool()) {
        report(job, {{"state", "failed"}, {"why", tr("The audiobook was deleted on Audiobookshelf")}});
        return;
    }
    if (!delivered)
        m_shelf->sync(book);
    QVariantMap state{{"state", serverId.isEmpty() ? "making" : delivered && !MadeBook::partial(meta) ? "done" : "ready"},
                      {"book", serverId}, {"files", files}, {"count", meta.value("chapterCount")},
                      {"why", delivered ? QString() : m_shelf->status()}};
    if (serverId.isEmpty())
        state.insert("progress", m_maker->current() == book ? qRound(m_maker->progress() * 20) / 20.0 : 0);
    // What the listener can hear now. While a chapter is on its way up, the numbers from before still hold.
    state.insert("made", delivered ? meta.value("nextChapter") : before.value("made", 0));
    state.insert("duration", delivered ? meta.value("duration") : before.value("duration", 0));
    state.insert("whole", MadeBook::wholeDuration(meta));
    report(job, state);
    if (!MadeBook::partial(meta))
        return;
    if (wish.value("all").toBool())
        m_maker->makeMore(book, 0);
    else if (delivered)
        follow(book, serverId);
}

void MakeWorker::follow(const QString &book, const QString &serverId)
{
    if (now() - m_followed.value(book) < kFollow)
        return;
    m_followed[book] = now();
    m_abs->getJson("/api/me/progress/" + serverId, [this, book](const QJsonDocument &doc) {
        const double at = doc.object().value("currentTime").toDouble();
        if (at > 0 && !doc.object().value("isFinished").toBool() && inTouch())
            m_maker->ahead(book, at, kAhead);
    }, [](int, const QString &) {});   // 404: not begun yet
}

void MakeWorker::letGo(const QString &job)
{
    const QVariantMap wish = JobDocs::read(JobDocs::Job, job), state = JobDocs::read(JobDocs::State, job);
    const QString itemId = state.value("itemId").toString();
    JobDocs::remove(JobDocs::State, job);
    m_sync->syncSoon();
    if (state.value("state") == "done" || state.value("state") == "failed")
        return;
    m_maker->stop("tts_" + itemId);
    if (wish.value("where") == "server")
        m_shelf->leaveAlone("tts_" + itemId);
}

void MakeWorker::report(const QString &job, QVariantMap state)
{
    state.insert("device", m_me);
    state.insert("itemId", JobDocs::read(JobDocs::Job, job).value("itemId"));
    QVariantMap before = JobDocs::read(JobDocs::State, job);
    before.remove("at");
    state.remove("at");
    if (before.contains("voice") && !state.contains("voice"))
        state.insert("voice", before.value("voice"));
    // Through JSON and back, so that numbers compare the same.
    if (QJsonObject::fromVariantMap(state) == QJsonObject::fromVariantMap(before))
        return;
    state.insert("at", now());
    JobDocs::write(JobDocs::State, job, state);
    m_sync->syncSoon();
}
