// MakeRequests implementation. A job is one document that only this device writes, unless someone
// pauses, changes or stops it on another one: {itemId, title, format, all, by,
// maker, makerName, at, where: "pc" | "server", since, new, wait, warning, asked, cancelled, paused, voice, go: changes with
// every "resume", server: its last answer}.
#include "MakeRequests.h"

#include "BookSender.h"
#include "BookTags.h"
#include "JobDocs.h"
#include "abs/AbsClient.h"
#include "account/SyncClient.h"
#include "core/Device.h"

#include <QDateTime>
#include <QSettings>
#include <QUuid>

#include <algorithm>

namespace {
constexpr double kAhead = 3600;                       // seconds; the same as in MakeWorker
constexpr qint64 kKeep = 30 * 86400000LL;             // how long old jobs and computers are remembered
qint64 now() { return QDateTime::currentMSecsSinceEpoch(); }
}

MakeRequests::MakeRequests(SyncClient *sync, AbsClient *abs, QObject *parent)
    : QObject(parent), m_sync(sync), m_abs(abs), m_sender(new BookSender(abs, this)), m_me(Device::id())
{
    m_stepsIn = QSettings().value("making/serverStepsIn", true).toBool();
    connect(&m_tick, &QTimer::timeout, this, &MakeRequests::tick);
    m_decide.setSingleShot(true);
    connect(&m_decide, &QTimer::timeout, this, &MakeRequests::decide);
    connect(sync, &SyncClient::synced, this, &MakeRequests::synced);
    connect(sync, &SyncClient::linkedChanged, this, &MakeRequests::changed);
    connect(abs, &AbsClient::librariesChanged, this, [this] { tick(); emit changed(); });   // signed in, or back online
    connect(m_sender, &BookSender::failed, this, &MakeRequests::said);
    connect(m_sender, &BookSender::sent, this, &MakeRequests::request);
    setPace({}, 15000);
}

void MakeRequests::setPace(const Pace &pace, int tickMs)
{
    m_pace = pace;
    m_decide.setInterval(int(pace.decide));
    m_tick.start(tickMs);
}

bool MakeRequests::available() const { return m_abs->loggedIn(); }

QVariantList MakeRequests::makers() const
{
    QVariantList out;
    if (m_sync->linked())
        for (const QString &id : JobDocs::ids(JobDocs::Maker))
            if (id != m_me)
                out.append(QVariantMap{{"id", id}, {"name", JobDocs::read(JobDocs::Maker, id).value("name")}, {"online", isOn(id)}});
    return out;
}

// The computer that was chosen last; until then this device where it is a computer itself, else the user's computer.
QString MakeRequests::target() const
{
    const QVariantList all = makers();
    const QString chosen = QSettings().value("making/target").toString();
    if (chosen == "here" || (chosen == "server" && available()))
        return chosen;
    for (const QVariant &m : all)
        if (m.toMap().value("id") == chosen)
            return chosen;
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    if (!all.isEmpty())
        return all.first().toMap().value("id").toString();
#endif
    return "here";
}

void MakeRequests::setTarget(const QString &target)
{
    QSettings().setValue("making/target", target);
    emit changed();
}

QStringList MakeRequests::voicesOf(const QString &target)
{
    return target == "server" ? QSettings().value("making/serverVoices").toStringList()
                              : JobDocs::read(JobDocs::Maker, target).value("voices").toStringList();
}

QString MakeRequests::voice() const
{
    const QString voice = QSettings().value("making/voice/" + target()).toString();
    return voices().contains(voice) ? voice : QString();
}

void MakeRequests::setVoice(const QString &voice)
{
    QSettings().setValue("making/voice/" + target(), voice);
    emit changed();
}

QVariantMap MakeRequests::bookVoices() const { return target() == "server" ? QVariantMap() : JobDocs::read(JobDocs::Maker, target()); }

void MakeRequests::changePreset(const QVariantMap &preset)
{
    const QString to = target();
    if (!bookVoices().contains("presets"))
        return;
    QVariantMap doc = preset;
    doc.insert({{"maker", to}, {"at", now()}});
    JobDocs::write(JobDocs::Preset, QUuid::createUuid().toString(QUuid::WithoutBraces), doc);
    m_sync->syncSoon();
    const QString name = JobDocs::read(JobDocs::Maker, to).value("name").toString();
    emit said(isOn(to) ? tr("%1 gets the change in about a minute.").arg(name) : tr("%1 gets the change when it is on again.").arg(name));
}

void MakeRequests::setServerStepsIn(bool on)
{
    m_stepsIn = on;
    QSettings().setValue("making/serverStepsIn", on);
    emit changed();
}

bool MakeRequests::isOn(const QString &maker) const
{
    return now() - JobDocs::read(JobDocs::Maker, maker).value("at").toLongLong() < m_pace.silent;
}

void MakeRequests::save(const QString &id, const QVariantMap &job)
{
    JobDocs::write(JobDocs::Job, id, job);
    m_sync->syncSoon();
    emit changed();
}

void MakeRequests::requestFile(const QUrl &file, const QString &title)
{
    emit said(tr("Putting \"%1\" on Audiobookshelf first…").arg(title));
    m_sender->send(file, title);
}

void MakeRequests::request(const QString &itemId, const QString &title, const QString &format)
{
    const QString to = target();
    if (to == "here" || itemId.isEmpty())
        return;
    for (const QString &id : JobDocs::ids(JobDocs::Job)) {   // once is enough
        const QVariantMap old = JobDocs::read(JobDocs::Job, id);
        const QString state = stateOf(id, old).value("state").toString();
        if (old.value("itemId") != itemId || !mine(old) || old.value("cancelled").toBool())
            continue;
        if (state != "failed" && state != "done" && state != "stopped") {
            emit said(tr("\"%1\" is being made already.").arg(title));
            return;
        }
        JobDocs::remove(JobDocs::Job, id);
    }
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QVariantMap job{{"itemId", itemId}, {"title", title}, {"format", format}, {"by", m_me}, {"at", now()}, {"since", now()},
                    {"voice", voice()}};
    if (to == "server") {
        job.insert("where", "server");
        save(id, job);
        askServer(id);
        return;
    }
    job.insert({{"where", "pc"}, {"maker", to}, {"makerName", JobDocs::read(JobDocs::Maker, to).value("name")}, {"new", true}});
    save(id, job);
    m_decide.start();
    m_sync->syncNow();   // is the computer on? `synced` or the timer goes on
}

void MakeRequests::synced()
{
    if (m_decide.isActive())
        decide();
    tick();
}

void MakeRequests::decide()
{
    m_decide.stop();
    const bool reached = m_sync->linked() && now() - m_sync->lastSyncAt() < m_pace.decide * 2;
    for (const QString &id : JobDocs::ids(JobDocs::Job)) {
        QVariantMap job = JobDocs::read(JobDocs::Job, id);
        if (!mine(job) || !job.contains("new"))
            continue;
        job.remove("new");
        job.insert("since", now());
        const QString name = job.value("makerName").toString();
        if ((reached && isOn(job.value("maker").toString())) || !m_stepsIn)
            save(id, job);
        else
            toServer(id, job, reached ? tr("%1 is off, so your server makes this audiobook.").arg(name)
                                      : tr("%1 can't be reached, so your server makes this audiobook.").arg(name));
    }
}

void MakeRequests::toServer(const QString &id, QVariantMap job, const QString &warning)
{
    job.insert({{"where", "server"}, {"since", now()}, {"warning", warning}, {"asked", false}, {"paused", false}, {"server", QVariantMap()}});
    QVariantMap state = JobDocs::read(JobDocs::State, id);
    if (state.value("state") == "paused")   // that was the computer
        state.insert("state", "asked");
    if (!state.value("book").toString().isEmpty())   // the server goes on after the computer's last chapter
        job.insert({{"audiobook", state.value("book")}, {"made", state.value("made")}, {"count", state.value("count")}, {"server", state}});
    save(id, job);
    if (!warning.isEmpty())
        emit warned(id, warning);
    askServer(id);
}

void MakeRequests::askServer(const QString &id)
{
    const QVariantMap job = JobDocs::read(JobDocs::Job, id);
    if (m_asking.contains(id) || !m_abs->loggedIn())
        return;
    m_asking.insert(id);
    const BookTags::Ask ask{job.value("all").toBool(), job.value("paused").toBool(), job.value("voice").toString(), job.value("audiobook").toString(), job.value("made").toInt(), job.value("count").toInt()};
    BookTags::ask(m_abs, job.value("itemId").toString(), ask, [this, id, asked = job](int status) {
        m_asking.remove(id);
        QVariantMap job = JobDocs::read(JobDocs::Job, id);
        if (job.isEmpty() || status == 0)
            return;   // the next tick tries again
        if (job.value("where") != "server" || job.value("cancelled").toBool()) {   // stopped while it was on its way
            job.insert({{"asked", true}, {"cancelled", true}});
            untag(id);
            return;
        }
        const auto same = [&](const char *k) { return job.value(k) == asked.value(k); };   // else the next tick asks for the new wish
        job.insert({{"asked", same("all") && same("paused") && same("voice")}, {"since", now()}});
        if (status != 200)
            job.insert("server", QVariantMap{{"state", "failed"}, {"why", status == 403
                ? tr("your Audiobookshelf account may not change books, which is how the server is asked") : tr("Audiobookshelf said %1").arg(status)}});
        save(id, job);
    });
}

void MakeRequests::stop(const QString &id)
{
    QVariantMap job = JobDocs::read(JobDocs::Job, id);
    if (job.value("where") == "server") {   // remembered until the server knows it
        job.insert("cancelled", true);
        save(id, job);
        untag(id);
        return;
    }
    JobDocs::remove(JobDocs::Job, id);      // MakeWorker stops when the job is gone
    m_sync->syncSoon();
    emit changed();
}

void MakeRequests::untag(const QString &id)
{
    if (m_asking.contains(id))
        return;   // askServer sees that it was cancelled
    m_asking.insert(id);
    BookTags::clear(m_abs, JobDocs::read(JobDocs::Job, id).value("itemId").toString(), [this, id](int status) {
        m_asking.remove(id);
        QVariantMap job = JobDocs::read(JobDocs::Job, id);
        if (status == 0 || !job.value("cancelled").toBool())
            return;
        if (!job.value("cleared").toBool()) {   // once more: the server may have been writing its state right then
            job.insert("cleared", true);
            save(id, job);
            return;
        }
        JobDocs::remove(JobDocs::Job, id);
        m_sync->syncSoon();
        emit changed();
    });
}

void MakeRequests::useServer(const QString &id) { toServer(id, JobDocs::read(JobDocs::Job, id), {}); }

void MakeRequests::waitForComputer(const QString &id)
{
    QVariantMap job = JobDocs::read(JobDocs::Job, id);
    const QString itemId = job.value("itemId").toString();
    // A new job for the computer; the old one stays until the server has stopped.
    QVariantMap next = job;
    for (const char *k : {"warning", "asked", "server", "audiobook", "made", "count", "paused", "cleared"})
        next.remove(k);
    next.insert({{"where", "pc"}, {"wait", true}, {"since", now()}});
    stop(id);
    save(QUuid::createUuid().toString(QUuid::WithoutBraces), next);
}

void MakeRequests::change(const QString &id, const QVariantMap &changes)
{
    QVariantMap job = JobDocs::read(JobDocs::Job, id);
    if (job.isEmpty())
        return;
    job.insert(changes);
    if (job.value("where") == "server")
        job.insert("asked", false);   // once more, with the other wish
    if (!mine(job))
        m_wished.insert(id);
    save(id, job);
    tick();
}

void MakeRequests::pause(const QString &id) { change(id, {{"paused", true}}); }
void MakeRequests::resume(const QString &id) { change(id, {{"paused", false}, {"go", QString::number(now())}}); }
void MakeRequests::setJobVoice(const QString &id, const QString &voice) { change(id, {{"voice", voice}}); }

bool MakeRequests::paused(const QVariantMap &job, const QVariantMap &state)
{
    // "here": at the computer that makes it, until somebody resumes it there or here.
    return job.value("paused").toBool() || (state.value("state") == "paused" && state.value("here").toBool() && state.value("go").toString() == job.value("go").toString());
}

void MakeRequests::makeAll(const QString &id)
{
    change(id, {{"all", true}});
}

QVariantMap MakeRequests::stateOf(const QString &id, const QVariantMap &job) const
{
    if (job.value("where") != "server")
        return JobDocs::read(JobDocs::State, id);
    const QVariantMap told = job.value("server").toMap();
    const QString state = told.value("state").toString();
    return state == "done" || state == "failed" || state == "stopped" ? told : m_seen.value(id, told);
}

void MakeRequests::tick()
{
    bool active = false;
    for (const QString &id : JobDocs::ids(JobDocs::Maker))
        if (id != m_me && now() - JobDocs::read(JobDocs::Maker, id).value("at").toLongLong() > kKeep)
            JobDocs::remove(JobDocs::Maker, id);
    for (const QString &id : JobDocs::ids(JobDocs::Preset))   // for a computer that never came back
        if (now() - JobDocs::read(JobDocs::Preset, id).value("at").toLongLong() > kKeep)
            JobDocs::remove(JobDocs::Preset, id);
    for (const QString &id : JobDocs::ids(JobDocs::Job)) {
        const QVariantMap job = JobDocs::read(JobDocs::Job, id);
        if (!mine(job)) {
            if (job.value("asked").toBool())
                m_wished.remove(id);
            if (job.value("where") == "server" && !job.value("cancelled").toBool()) {
                if (job.value("asked").toBool())
                    watchServer(id, job);
                else if (m_wished.contains(id))   // the device that asked may be off
                    askServer(id);
            }
            noticeGrowth(stateOf(id, job));
            continue;
        }
        const QString state = stateOf(id, job).value("state").toString();
        if (job.value("cancelled").toBool()) {
            untag(id);
        } else if (now() - job.value("since").toLongLong() > kKeep && (state == "done" || state == "failed" || state == "stopped")) {
            JobDocs::remove(JobDocs::Job, id);
            continue;
        } else if (job.value("where") == "server") {
            if (!job.value("asked").toBool())
                askServer(id);
            else if (state != "done" && state != "failed" && state != "stopped")
                watchServer(id, job);
        } else if (!job.contains("new")) {
            watchComputer(id, job);
        } else if (!m_decide.isActive()) {   // the app was closed before it knew
            m_decide.start();
        }
        noticeGrowth(stateOf(id, job));
        active = active || ((state != "paused" || !paused(job, stateOf(id, job))) && state != "done" && state != "failed" && state != "stopped");
    }
    m_sync->setFast("requests", active);
    emit changed();   // "is on" depends on the time
}

void MakeRequests::watchComputer(const QString &id, QVariantMap job)
{
    const QVariantMap state = JobDocs::read(JobDocs::State, id);
    const QString phase = state.value("state").toString(), name = job.value("makerName").toString();
    // Only when we would know better: without a sync of our own, silence says nothing about the computer.
    // After "resume" too: nobody listened closely while it was paused.
    const bool weKnow = m_sync->linked() && now() - m_sync->lastSyncAt() < 60000 && m_sync->lastSyncAt() > job.value("go").toLongLong();
    if (!m_stepsIn || paused(job, state) || job.value("wait").toBool() || phase == "done" || phase == "failed" || !weKnow)
        return;
    const bool on = isOn(job.value("maker").toString());
    if (on && (!phase.isEmpty() || now() - job.value("since").toLongLong() < m_pace.answer))
        return;
    // A book that is started can wait until the listener needs more of it: the computer may be back by then.
    const QString book = state.value("book").toString();
    const double place = !book.isEmpty() && m_placeOf ? m_placeOf(book) : 0;
    if (!book.isEmpty() && !job.value("all").toBool() && (place <= 0 || state.value("duration").toDouble() - place > kAhead))
        return;
    toServer(id, job, on ? tr("%1 doesn't answer, so your server makes this audiobook.").arg(name)
                 : book.isEmpty() ? tr("%1 went off, so your server makes this audiobook.").arg(name)
                                  : tr("%1 is off, so your server goes on with this audiobook. The voice may change.").arg(name));
}

void MakeRequests::watchServer(const QString &id, const QVariantMap &)
{
    if (m_asking.contains(id) || !m_abs->loggedIn())
        return;
    m_asking.insert(id);
    BookTags::look(m_abs, JobDocs::read(JobDocs::Job, id).value("itemId").toString(), [this, id](int status, const QVariantMap &found) {
        m_asking.remove(id);
        QVariantMap job = JobDocs::read(JobDocs::Job, id), state = found;
        if (status == 404)
            state = {{"state", "failed"}, {"why", tr("the ebook was deleted")}};
        else if (status != 200)
            return;
        if (job.isEmpty() || job.value("cancelled").toBool() || job.value("where") != "server")
            return;
        if (!mine(job)) {   // that device keeps the document, and takes the tags off at the end
            if (state.value("state") != "" && state != m_seen.value(id)) {
                m_seen.insert(id, state);
                noticeGrowth(state);
                emit changed();
            }
            return;
        }
        if (state.value("state") == "")
            state = {{"state", "stopped"}};   // the tag was taken off somewhere else
        if (const QStringList voices = state.take("voices").toStringList(); !voices.isEmpty() && voices != voicesOf("server"))
            QSettings().setValue("making/serverVoices", voices);
        // The server writes tags too, and may have put back the ones from before our last wish.
        const QVariantMap wish = state.take("wish").toMap();
        if (!wish.isEmpty() && state.value("state") != "failed" && state.value("state") != "done"
            && (wish.value("all").toBool() != job.value("all").toBool() || wish.value("paused").toBool() != job.value("paused").toBool()
                || wish.value("voice").toString() != job.value("voice").toString())) {
            job.insert("asked", false);
            save(id, job);
        }
        const QVariantMap before = job.value("server").toMap();
        if (state.value("book").toString().isEmpty() && !before.value("book").toString().isEmpty())   // begun by the computer
            for (const char *k : {"book", "made", "files", "count", "duration", "whole"})
                state.insert(k, before.value(k));
        if (QJsonObject::fromVariantMap(state) == QJsonObject::fromVariantMap(before))
            return;
        job.insert("server", state);
        save(id, job);
        noticeGrowth(state);
        if (state.value("state") == "done" || state.value("state") == "failed")   // read; nobody else needs the tags
            BookTags::clear(m_abs, job.value("itemId").toString(), [](int) {});
    });
}

void MakeRequests::noticeGrowth(const QVariantMap &state)
{
    const QString book = state.value("book").toString();
    const int files = state.value("files").toInt();
    if (!book.isEmpty() && std::exchange(m_files[book], files) != files)
        emit grown(book);
}

QVariantMap MakeRequests::growing(const QString &itemId) const
{
    for (const QString &id : JobDocs::ids(JobDocs::Job)) {
        const QVariantMap job = JobDocs::read(JobDocs::Job, id), state = stateOf(id, job);
        const QString phase = state.value("state").toString();
        if (!itemId.isEmpty() && state.value("book") == itemId && !job.value("cancelled").toBool() && phase != "failed" && phase != "stopped")
            return {{"files", state.value("files")}, {"whole", state.value("whole")}, {"done", phase == "done"}};
    }
    return {};
}

QString MakeRequests::describe(const QVariantMap &job, const QVariantMap &state) const
{
    const QString phase = state.value("state").toString(), name = job.value("makerName").toString();
    const bool server = job.value("where") == "server", quiet = now() - job.value("since").toLongLong() > m_pace.answer;
    const int made = state.value("made").toInt(), count = state.value("count").toInt();
    const QString who = server ? tr("Your server") : name;
    if (phase == "failed")
        return tr("%1 could not make it: %2").arg(who, state.value("why").toString());
    if (phase == "stopped")
        return tr("Stopped on the server.");
    if (phase == "done")
        return tr("Done, all %1 chapters are on Audiobookshelf.").arg(count);
    const bool off = !server && !isOn(job.value("maker").toString());
    if (paused(job, state)) {
        const QString ready = made > 0 ? ' ' + tr("%1 of %2 chapters are ready.").arg(made).arg(count) : QString();
        return (phase == "paused" ? tr("Paused.") : off ? tr("Paused. %1 is off.").arg(name) : tr("Pausing…")) + ready;
    }
    if (job.contains("new"))
        return tr("Looking whether %1 is on…").arg(name);
    if (off)
        return made > 0 ? tr("%1 is off. %2 of %3 chapters are ready.").arg(name).arg(made).arg(count)
                        : tr("Waits until %1 is on.").arg(name);
    if (phase == "ready")
        return tr("%1 of %2 chapters are ready. The next ones follow while you listen.").arg(made).arg(count);
    if (phase == "paused")
        return tr("%1 goes on in a moment.").arg(who);
    if (phase == "queued")
        return tr("%1 is still busy with another book.").arg(name);
    if (phase == "making")
        return server && count > 0 ? tr("Your server makes chapter %1 of %2.").arg(made + 1).arg(count) : tr("%1 makes the first chapters.").arg(who);
    if (server && quiet)
        return tr("Your server hasn't answered yet. It may be busy with another book, or it doesn't run Read4U.");
    return server ? tr("Your server was asked.") : tr("%1 was asked.").arg(name);
}

QVariantList MakeRequests::jobs() const
{
    QVariantList out;
    for (const QString &id : JobDocs::ids(JobDocs::Job)) {
        const QVariantMap job = JobDocs::read(JobDocs::Job, id), state = stateOf(id, job);
        if (job.value("cancelled").toBool() || (!mine(job) && job.value("where") == "pc" && job.value("maker") == m_me))
            continue;   // what this computer makes is among its own books
        const QString phase = state.value("state").toString();
        const bool over = phase == "done" || phase == "failed" || phase == "stopped", server = job.value("where") == "server";
        const int count = state.value("count").toInt();
        out.append(QVariantMap{
            {"id", id}, {"itemId", job.value("itemId")}, {"title", job.value("title")}, {"text", describe(job, state)}, {"at", job.value("at")}, {"state", phase},
            {"warning", server && !over ? job.value("warning").toString() : QString()},
            {"progress", count > 0 ? state.value("made").toDouble() / count : state.value("progress").toDouble()},
            {"book", state.value("book").toString()}, {"canStop", !over},
            {"canUseServer", !server && phase != "done" && !job.contains("new")},
            {"canWait", server && !over && !job.value("maker").toString().isEmpty() && state.value("book").toString().isEmpty()},
            {"paused", !over && paused(job, state)}, {"voice", job.value("voice").toString()}, {"voices", voicesOf(server ? "server" : job.value("maker").toString())},
            {"canMakeAll", phase == "ready" && !job.value("all").toBool()}});
    }
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) { return a.toMap().value("at").toLongLong() > b.toMap().value("at").toLongLong(); });
    return out;
}
