// Read4USetup implementation: runs `r4u info`, `use`, `device` and `setup` with the chosen setup, reads the
// answers, and keeps the program path and the choice in QSettings.
#include "Read4USetup.h"

#include "HostProgram.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QUrl>

Read4USetup::Read4USetup(QObject *parent) : QObject(parent)
{
    QSettings s;
    m_path = s.value("audiobookMaker/r4uPath", "r4u").toString();   // the key from before this class
    m_own = s.value("read4u/own", false).toBool();
}

void Read4USetup::setPath(const QString &p)
{
    const QString path = QUrl(p).isLocalFile() ? QUrl(p).toLocalFile() : p.trimmed().isEmpty() ? QString("r4u") : p.trimmed();
    if (path != m_path) {
        m_path = path;
        QSettings().setValue("audiobookMaker/r4uPath", m_path);
        m_ready = false;
        refresh();
    }
    emit changed();   // also puts a cleared field back
}

void Read4USetup::setOwn(bool own)
{
    if (own == m_own)
        return;
    m_own = own;
    QSettings().setValue("read4u/own", own);
    m_ready = false;   // the voices shown belong to the other setup
    refresh();
}

void Read4USetup::prepare(QProcess *p, const QStringList &args, bool watched) const
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove("READ4U_APP");   // never inherit another app's setup
    if (m_own)
        env.insert("READ4U_APP", "tympanicz");
    p->setProcessEnvironment(env);
    HostProgram::set(p, m_path, args, m_own ? QStringList{"READ4U_APP=tympanicz"} : QStringList{"-u", "READ4U_APP"}, watched);
}

void Read4USetup::refresh()
{
    if (m_changing)
        return;   // asks again when the change is done
    m_status = tr("Asking Read4U…");
    run({"info"});
}

void Read4USetup::setVoice(const QString &label) { run({"use", label, "--studio"}); }
void Read4USetup::setDevice(const QString &device) { run({"device", device}); }

void Read4USetup::openSetup()
{
    QProcess p;
    prepare(&p, {"setup"}, false);   // the window may outlive Tympanicz
    m_status = p.startDetached() ? tr("Read4U's settings window is opening. When you are done there, press Check again.")
                                 : tr("Could not start %1.").arg(m_path);
    emit changed();
}

void Read4USetup::run(const QStringList &args)
{
    if (m_changing)
        return;
    m_changing = args.first() != "info";
    if (m_proc) {   // an outdated question
        m_proc->disconnect(this);
        m_proc->kill();
        m_proc->deleteLater();
    }
    m_proc = new QProcess(this);
    prepare(m_proc, args);
    connect(m_proc, &QProcess::finished, this, [this](int code, QProcess::ExitStatus st) {
        finished(st == QProcess::NormalExit && code == 0);
    });
    connect(m_proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)   // a crash also ends in finished
            finished(false);
    });
    m_proc->start();
    emit changed();
}

void Read4USetup::finished(bool ok)
{
    const bool info = !m_changing;
    m_changing = false;
    QProcess *p = m_proc;
    m_proc = nullptr;
    p->deleteLater();
    // On the host, env(1) starts r4u and ends with 127 when there is no such program.
    if (p->error() == QProcess::FailedToStart || (p->program() == "flatpak-spawn" && p->exitCode() == 127)) {
        unusable(tr("Read4U isn't installed here (no program \"%1\"). Get it from github.com/Evelynnsrepos/Reed4U, then check again.").arg(m_path));
    } else if (!info && (ok || !m_ready)) {   // not ready: the setup was switched meanwhile
        refresh();
    } else if (!info) {
        m_status = HostProgram::error(p);
        emit changed();   // the pickers go back to what is really set
    } else if (!ok || !apply(p->readAllStandardOutput())) {
        const QString why = HostProgram::error(p);
        if (why.contains("flatpak override"))
            unusable(tr("Read4U could not start: %1").arg(why));
        else
            unusable(tr("This Read4U is too old for these settings, or it could not start. Update Read4U, then check again.")
                     + (why.isEmpty() ? QString() : "\n" + why));
    }
}

void Read4USetup::unusable(const QString &why)
{
    m_ready = false;
    m_status = why;
    emit changed();
}

bool Read4USetup::apply(const QByteArray &info)
{
    const QJsonObject o = QJsonDocument::fromJson(info).object();
    const QString version = o.value("version").toString();
    if (version.isEmpty())
        return false;
    m_ready = true;
    m_voice = o.value("profiles").toObject().value("en").toObject().value("studio").toString();
    m_device = o.value("device").toString();
    m_voices.clear();
    m_myVoices.clear();
    const QJsonArray engines = o.value("engines").toArray();
    for (const QJsonValue &v : o.value("voices").toArray()) {
        const QString label = v.toObject().value("label").toString(), engine = v.toObject().value("engine").toString();
        m_voices << label;
        if (engine == "kokoro" || engines.contains(engine))   // it lists voices whose engine isn't installed, too
            m_myVoices << label;
    }
    for (const QJsonValue &v : o.value("builtin").toArray())
        m_voices << v.toString();
    if (!m_voice.isEmpty() && !m_voices.contains(m_voice))
        m_voices.prepend(m_voice);   // written into the config by hand
    m_voices.removeDuplicates();
    m_status = o.value("app").toString().isEmpty() ? tr("Read4U %1, using your own Read4U voices and settings.").arg(version)
                                                   : tr("Read4U %1, using voices and settings just for Tympanicz.").arg(version);
    emit changed();
    return true;
}
