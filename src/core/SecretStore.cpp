// SecretStore implementation: runs one QtKeychain job per call and waits for it. On Android,
// secrets go to the app's private settings instead (see below).
#include "core/SecretStore.h"

#include <QEventLoop>
#include <QLoggingCategory>
#if __has_include(<qt6keychain/keychain.h>)
#include <qt6keychain/keychain.h>   // the system's copy
#else
#include <qtkeychain/keychain.h>
#endif
#ifdef Q_OS_ANDROID
#include <QCryptographicHash>
#include <QSettings>
#endif

namespace {
const QString kService = QStringLiteral("io.github.evelynnsrepos.tympanicz");

bool run(QKeychain::Job &job)
{
    // Linux without any secret service: QtKeychain keeps the value in its own settings
    // file instead (the same protection tokens had before the keychain move).
    job.setInsecureFallback(true);
    job.setAutoDelete(false);
    QEventLoop loop;
    QObject::connect(&job, &QKeychain::Job::finished, &loop, &QEventLoop::quit);
    job.start();
    loop.exec();
    if (job.error() != QKeychain::NoError && job.error() != QKeychain::EntryNotFound)
        qWarning("Keychain %s failed: %s", job.key().toUtf8().constData(), job.errorString().toUtf8().constData());
    return job.error() == QKeychain::NoError;
}
}

static bool s_unsaved = false;
bool SecretStore::unsaved() { return s_unsaved; }

#ifdef Q_OS_ANDROID
// QtKeychain's Android backend encrypts with one RSA block (max 245 bytes), so Audiobookshelf's
// longer JWT tokens never saved and every start needed a new login. The app's own settings live
// in its private data folder, which other apps can't read, and auto-backup is off in the manifest.
namespace {
QString settingsKey(const QString &key)
{
    return "secrets/" + QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha1).toHex();
}
}

QString SecretStore::read(const QString &key) { return QSettings().value(settingsKey(key)).toString(); }

bool SecretStore::write(const QString &key, const QString &value)
{
    QSettings s;
    if (value.isEmpty())
        s.remove(settingsKey(key));
    else
        s.setValue(settingsKey(key), value);
    s.sync();
    return s.status() == QSettings::NoError;
}

void SecretStore::remove(const QString &key) { QSettings().remove(settingsKey(key)); }
#else
QString SecretStore::read(const QString &key)
{
    QKeychain::ReadPasswordJob job(kService);
    job.setKey(key);
    return run(job) ? job.textData() : QString();
}

bool SecretStore::write(const QString &key, const QString &value)
{
    if (value.isEmpty()) {
        remove(key);
        return true;
    }
    QKeychain::WritePasswordJob job(kService);
    job.setKey(key);
    job.setTextData(value);
    s_unsaved = !run(job);
    return !s_unsaved;
}

void SecretStore::remove(const QString &key)
{
    QKeychain::DeletePasswordJob job(kService);
    job.setKey(key);
    run(job);
}
#endif
