// Read4USetup (QML: Read4U): where the r4u program is and whose settings it uses: the person's usual Read4U
// setup, or one just for Tympanicz (READ4U_APP=tympanicz: own voices, settings and daemon). Every r4u process
// of the app is set up here. Shows and changes the audiobook voices, the device, the graphics card limit and the book
// presets through `r4u info`, `use`, `device`, `gpu` and `preset`, and lifts a pause that was set in Read4U (`books`).
// Cloning and the rest happen in Read4U's own window. What an older Read4U doesn't list in `info` is never
// called: it would read the words aloud.
// The contract is Read4U's docs/INTEGRATION.md.
#pragma once

#include <QObject>
#include <QStandardPaths>
#include <QStringList>
#include <QVariantMap>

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
    Q_PROPERTY(QString germanVoice READ germanVoice NOTIFY changed)
    Q_PROPERTY(QStringList germanVoices READ germanVoices NOTIFY changed)   // empty: an older Read4U
    // What one book can be read with: "preset:<name>" (a voice per language and a quality), then the voices the person
    // set up and named in Read4U that can speak here.
    Q_PROPERTY(QStringList choices READ choices NOTIFY changed)
    // For making presets, also from another device (MakeWorker): {voices: choices, presets: [{name, quality, en, de,
    // own}], en, de: labels to choose from}. Without `presets` in an older Read4U.
    Q_PROPERTY(QVariantMap bookVoices READ bookVoices NOTIFY changed)
    Q_PROPERTY(int gpuLimit READ gpuLimit NOTIFY changed)       // percent, 100 = none; 0 = Read4U is too old for it
    Q_PROPERTY(bool booksPaused READ booksPaused NOTIFY changed)   // in Read4U, for every program on this computer
    Q_PROPERTY(QString device READ device NOTIFY changed)       // "auto", "gpu" or "cpu"

public:
    explicit Read4USetup(QObject *parent = nullptr);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setVoice(const QString &label, const QString &lang = {});   // for books; empty = English
    Q_INVOKABLE void setDevice(const QString &device);
    Q_INVOKABLE void setGpuLimit(int percent);
    // {name, quality, en, de}, an empty voice = the audiobook voice. The input may come from another device: false, and
    // nothing happens, unless every value is one that Read4U here offers.
    Q_INVOKABLE bool savePreset(const QVariantMap &preset);
    Q_INVOKABLE bool removePreset(const QString &name);   // `best` and `fast` go back to what they were
    Q_INVOKABLE void resumeBooks();
    Q_INVOKABLE void openSetup();
    // For the user: "Fast", or a voice with whether it is fast.
    Q_INVOKABLE static QString describe(const QString &choice);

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
    QString germanVoice() const { return m_germanVoice; }
    QStringList germanVoices() const { return m_germanVoices; }
    QStringList choices() const { return m_choices; }
    QVariantMap bookVoices() const;
    int gpuLimit() const { return m_gpuLimit; }
    bool booksPaused() const { return m_booksPaused; }
    QString device() const { return m_device; }

signals:
    void changed();

private:
    void run(const QStringList &args);   // `info`, or a change followed by `info`; changes wait for each other
    void finished(bool ok);
    bool apply(const QByteArray &info);
    void unusable(const QString &why);

    QString m_path, m_status, m_voice, m_germanVoice, m_device;
    QStringList m_voices, m_germanVoices, m_choices;
    QVariantList m_presets;
    QList<QStringList> m_next;    // changes that wait
    int m_gpuLimit = 0;
    QProcess *m_proc = nullptr;   // the running question or change
    bool m_own = false, m_ready = false, m_changing = false, m_booksPaused = false, m_knowsPresets = false, m_knowsVoices = false;
};
