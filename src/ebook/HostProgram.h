// HostProgram: how Tympanicz starts the voice programs installed on the computer (Piper, Read4U). Inside the
// Flatpak, a program that isn't in the sandbox is started on the host through flatpak-spawn, which the user has
// to allow once (see README).
#pragma once

#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>

namespace HostProgram {

inline bool onHost(const QString &program)
{
    return QFile::exists("/.flatpak-info") && QStandardPaths::findExecutable(program).isEmpty();
}

// Sets the program and arguments; the caller starts it. `env` is a list of arguments for env(1), such as
// {"-u", "NAME"} or {"NAME=value"}: the host does not see the environment set on the QProcess.
// `watched`: a program on the host ends together with this process.
inline void set(QProcess *p, const QString &program, const QStringList &args, const QStringList &env = {}, bool watched = true)
{
    if (!onHost(program)) {
        p->setProgram(program);
        p->setArguments(args);
        return;
    }
    QStringList all{"--host"};
    if (watched)
        all << "--watch-bus";
    if (!env.isEmpty())
        all << "env" << env;
    p->setProgram("flatpak-spawn");
    p->setArguments(all << program << args);
}

// What a program that stopped said on stderr, or how to allow it when the Flatpak may not start it.
inline QString error(QProcess *p)
{
    QString said = QString::fromUtf8(p->readAllStandardError());
    said = said.remove(QRegularExpression(R"re((?m)^\{"at": .*$)re")).trimmed();   // r4u's sentence times aren't the reason
    if (p->program() == "flatpak-spawn" && said.contains("org.freedesktop.DBus.Error"))
        return QCoreApplication::translate("HostProgram", "the Flatpak may not start programs on your computer. Allow it once in a terminal, then restart Tympanicz: %1")
            .arg("flatpak override --user --talk-name=org.freedesktop.Flatpak io.github.evelynnsrepos.tympanicz");
    return said.right(200);
}

}
