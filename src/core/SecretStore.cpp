// SecretStore implementation: runs one QtKeychain job per call and waits for it.
#include "core/SecretStore.h"

#include <QEventLoop>
#include <QLoggingCategory>
#include <qtkeychain/keychain.h>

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
    return run(job);
}

void SecretStore::remove(const QString &key)
{
    QKeychain::DeletePasswordJob job(kService);
    job.setKey(key);
    run(job);
}
