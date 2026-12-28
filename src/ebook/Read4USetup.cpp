// Read4USetup implementation: runs `r4u info` and the changes with the chosen setup, reads the
// answers, and keeps the program path and the choice in QSettings.
#include "Read4USetup.h"

#include "HostProgram.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>

#include <utility>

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

void Read4USetup::setVoice(const QString &label, const QString &lang)
{
    run(lang.isEmpty() ? QStringList{"use", label, "--studio"} : QStringList{"use", label, "--studio", "--lang", lang});
}
void Read4USetup::setDevice(const QString &device) { run({"device", device}); }

void Read4USetup::setGpuLimit(int percent)
{
    if (m_gpuLimit > 0)
        run({"gpu", QString::number(qBound(10, percent, 100))});
}

void Read4USetup::resumeBooks()
{
    if (!m_booksPaused)
        return;
    m_booksPaused = false;   // or a request would be answered with the old state until r4u has said so
    run({"books", "resume"});
}

bool Read4USetup::savePreset(const QVariantMap &preset)
{
    static const QRegularExpression fits(QRegularExpression::anchoredPattern(R"re(\w[\w -]{0,39})re"), QRegularExpression::UseUnicodePropertiesOption);
    const QString name = preset.value("name").toString().simplified(), quality = preset.value("quality").toString(),
        en = preset.value("en").toString(), de = preset.value("de").toString();
    if (!m_ready || !m_knowsPresets || !fits.match(name).hasMatch() || !QStringList{"best", "balanced", "fast", "auto"}.contains(quality)
        || (!en.isEmpty() && !m_voices.contains(en)) || (!de.isEmpty() && !m_germanVoices.contains(de)))
        return false;
    run({"preset", name, "--voice", en.isEmpty() ? "studio" : en, "--lang", "en", "--quality", quality});
    run({"preset", name, "--voice", de.isEmpty() ? "studio" : de, "--lang", "de"});
    return true;
}

bool Read4USetup::removePreset(const QString &name)
{
    for (const QVariant &p : std::as_const(m_presets))
        if (p.toMap().value("name") == name && p.toMap().value("own").toBool()) {
            run({"preset", name, "--remove"});
            return true;
        }
    return false;
}

QVariantMap Read4USetup::bookVoices() const
{
    QVariantMap out{{"voices", m_choices}};
    if (m_knowsPresets)
        out.insert({{"presets", m_presets}, {"en", m_voices}, {"de", m_germanVoices}});
    return out;
}

QString Read4USetup::describe(const QString &choice)
{
    if (choice.startsWith("preset:")) {
        const QString name = choice.mid(7);
        return name == "best" ? tr("Best quality") : name == "fast" ? tr("Fast") : name;
    }
    const QString engine = choice.section(':', 0, 0);
    if (engine == "kokoro" || engine == "pocket")
        return tr("%1 (fast)").arg(choice);
    return engine == "voxcpm" ? tr("%1 (most natural, slow)").arg(choice) : choice;
}

void Read4USetup::openSetup()
{
    QProcess p;
    prepare(&p, {m_knowsVoices ? "voices" : "setup"}, false);   // the window may outlive Tympanicz
    m_status = p.startDetached() ? tr("Read4U's settings window is opening. When you are done there, press Check again.")
                                 : tr("Could not start %1.").arg(m_path);
    emit changed();
}

void Read4USetup::run(const QStringList &args)
{
    if (m_changing) {   // `info` follows anyway
        if (args.first() != "info")
            m_next.append(args);
        return;
    }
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
    const QList<QStringList> next = std::exchange(m_next, {});
    if (!info && ok && m_ready && !next.isEmpty()) {
        m_next = next.mid(1);
        run(next.first());
        return;
    }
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
    m_choices.clear();
    m_presets.clear();
    const QJsonArray engines = o.value("engines").toArray();
    const auto speaks = [&](const QString &engine) { return engine == "kokoro" || engines.contains(engine); };   // it lists others, too
    QStringList mine;
    QHash<QString, QString> engineOf;
    m_knowsVoices = o.contains("presets");
    for (const QJsonValue &v : o.value("voices").toArray()) {
        const QString label = v.toObject().value("label").toString(), engine = v.toObject().value("engine").toString();
        m_voices << label;
        engineOf.insert(label, engine);
        if (speaks(engine))
            mine << label;
        m_knowsVoices = m_knowsVoices && v.toObject().contains("preset");
    }
    m_germanVoice = o.value("profiles").toObject().value("de").toObject().value("studio").toString();
    m_germanVoices.clear();
    if (o.value("presets").toObject().contains("de")) {
        m_germanVoices = m_voices + o.value("presets").toObject().value("de").toVariant().toStringList();
        if (!m_germanVoice.isEmpty() && !m_germanVoices.contains(m_germanVoice))
            m_germanVoices.prepend(m_germanVoice);
        m_germanVoices.removeDuplicates();
    }
    m_gpuLimit = o.value("gpu_limit").toInt();
    m_booksPaused = o.value("books_paused").toBool();
    m_knowsPresets = o.contains("book_presets") && !m_germanVoices.isEmpty();
    for (const QJsonValue &v : m_knowsPresets ? o.value("book_presets").toArray() : QJsonArray()) {
        const QJsonObject p = v.toObject(), says = p.value("voices").toObject();
        const QString name = p.value("name").toString(), en = says.value("en").toString(), de = says.value("de").toString();
        m_presets.append(QVariantMap{{"name", name}, {"quality", p.value("quality").toString()}, {"en", en}, {"de", de}, {"own", p.value("own").toBool()}});
        if (speaks(engineOf.value(en, en.section(':', 0, 0))) || speaks(engineOf.value(de, de.section(':', 0, 0))))
            m_choices << "preset:" + name;
    }
    m_choices += mine;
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
