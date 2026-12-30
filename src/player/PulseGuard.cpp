// PulseGuard implementation: the app's own pa_context_get_state comes before libpulse's for every library in the
// process. No connection counts as a failed one, which Qt handles; everything else goes to libpulse.
#include "PulseGuard.h"

#include <QAudioSink>
#include <QBuffer>
#include <QMediaDevices>
#include <QMutex>
#include <QTimer>
#include <dlfcn.h>

namespace {
constexpr int kFailed = 5, kTerminated = 6;   // PA_CONTEXT_*, part of libpulse's stable interface
constexpr int kReopenMs = 4000;               // Qt connects again after 3 seconds
// shortcut: Qt gives up when the sound server is still away then, and there is no sound until the app starts again;
// drop this file once Qt checks its connection itself.
// Never destroyed: Qt closes its connection while the app exits.
QMutex &lock = *new QMutex;
QList<QTimer *> &timers = *new QList<QTimer *>;

void lost()
{
    QMutexLocker locker(&lock);
    for (QTimer *t : std::as_const(timers))
        QMetaObject::invokeMethod(t, [t] {
            if (!t->isActive())
                t->start();
        }, Qt::QueuedConnection);
}
}

void PulseGuard::connectHere()
{
    const QAudioDevice speakers = QMediaDevices::defaultAudioOutput();
    if (speakers.isNull())
        return;
    QBuffer nothing;
    nothing.open(QIODevice::ReadOnly);
    QAudioSink sink(speakers, speakers.preferredFormat());
    sink.start(&nothing);
    sink.stop();
}

void PulseGuard::onLost(QObject *owner, std::function<void()> reopen)
{
    auto *t = new QTimer(owner);
    t->setSingleShot(true);
    t->setInterval(kReopenMs);
    QObject::connect(t, &QTimer::timeout, owner, std::move(reopen));
    QObject::connect(t, &QObject::destroyed, [t] {
        QMutexLocker locker(&lock);
        timers.removeOne(t);
    });
    QMutexLocker locker(&lock);
    timers.append(t);
}

extern "C" Q_DECL_EXPORT int pa_context_get_state(const void *context)
{
    using Ask = int (*)(const void *);
    static const Ask ask = reinterpret_cast<Ask>(dlsym(RTLD_NEXT, "pa_context_get_state"));
    const int state = context && ask ? ask(context) : kFailed;
    if (state == kFailed || state == kTerminated)
        lost();
    return state;
}
