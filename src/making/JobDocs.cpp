// JobDocs implementation. Reading and writing goes through LocalDocs, so the folder and the allowed names are
// the same as for documents that come from the sync server.
#include "JobDocs.h"

#include "account/LocalDocs.h"

#include <QJsonObject>

namespace {
QString keyOf(const QString &kind, const QString &id) { return kind + '/' + id + ".json"; }
}

QStringList JobDocs::ids(const QString &kind)
{
    QStringList out = LocalDocs::files(kind);
    for (QString &f : out)
        f.chop(5);
    return out;
}

QVariantMap JobDocs::read(const QString &kind, const QString &id) { return LocalDocs::read(keyOf(kind, id)).toObject().toVariantMap(); }
void JobDocs::write(const QString &kind, const QString &id, const QVariantMap &doc) { LocalDocs::write(keyOf(kind, id), QJsonObject::fromVariantMap(doc), false); }
void JobDocs::remove(const QString &kind, const QString &id) { LocalDocs::write(keyOf(kind, id), {}, true); }

bool JobDocs::concerns(const QStringList &syncedKeys)
{
    for (const QString &k : syncedKeys)
        if (k.startsWith(Maker + '/') || k.startsWith(Job + '/') || k.startsWith(State + '/') || k.startsWith(Preset + '/'))
            return true;
    return false;
}
