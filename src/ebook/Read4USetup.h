// Read4USetup (QML: Read4U): where the r4u program is and whose settings it uses: the person's usual Read4U
// setup, or one just for Tympanicz (READ4U_APP=tympanicz: own voices, settings and daemon). Every r4u process
// of the app is set up here. Shows and changes the audiobook voice and the device through `r4u info`, `r4u use`
// and `r4u device`; cloning and the rest happen in Read4U's own window (`r4u setup`).
// The contract is Read4U's docs/INTEGRATION.md.
#pragma once

#include <QObject>
#include <QStandardPaths>
#include <QStringList>

class QProcess;

class Read4USetup : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY changed)
    Q_PROPERTY(bool own READ own WRITE setOwn NOTIFY changed)   // just for Tympanicz
    Q_PROPERTY(bool ready READ ready NOTIFY changed)            // `r4u info` answered: voice, voices and device are known
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString voice READ voice NOTIFY changed)         // the audiobook ("studio") voice for English
    Q_PROPERTY(QStringList voices READ voices NOTIFY changed)
    // Those the person set up and named in Read4U (a fast one, a careful one, ...) and that can speak here.
    Q_PROPERTY(QStringList myVoices READ myVoices NOTIFY changed)
    Q_PROPERTY(QString device READ device NOTIFY changed)       // "auto", "gpu" or "cpu"

public:
    explicit Read4USetup(QObject *parent = nullptr);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setVoice(const QString &label);
    Q_INVOKABLE void setDevice(const QString &device);
    Q_INVOKABLE void openSetup();

    // Program, arguments and environment of an r4u process; the caller starts it.
    void prepare(QProcess *p, const QStringList &args, bool watched = true) const;

    QString path() const { return m_path; }
    // Whether the program is there, without starting it. In the Flatpak a program on the host is not seen.
    bool installed() const { return !QStandardPaths::findExecutable(m_path).isEmpty(); }
    void setPath(const QString &p);
    bool own() const { return m_own; }
    void setOwn(bool own);
    bool ready() const { return m_ready; }
    bool busy() const { return m_proc; }
    QString status() const { return m_status; }
    QString voice() const { return m_voice; }
    QStringList voices() const { return m_voices; }
    QStringList myVoices() const { return m_myVoices; }
    QString device() const { return m_device; }

signals:
    void changed();

private:
    void run(const QStringList &args);   // `info`, or a change followed by `info`
    void finished(bool ok);
    bool apply(const QByteArray &info);
    void unusable(const QString &why);

    QString m_path, m_status, m_voice, m_device;
    QStringList m_voices, m_myVoices;
    QProcess *m_proc = nullptr;   // the running question or change
    bool m_own = false, m_ready = false, m_changing = false;
};
