// JobDocs: the small files behind making an audiobook on another device (docs/REMOTE-MAKING.md), in
// <AppData>/making/<kind>/<id>.json. SyncClient carries them between the user's devices (LocalDocs). Every kind
// has one writer: Maker the computer that makes books, Job the device that asks, State the computer again, Preset the
// device where somebody made a Read4U preset for that computer, which removes it once it is done. SharedBooks: Made
// and Folder the device that has these books, Wish the device that asks, removed by the one that does it.
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace JobDocs {

inline const QString Maker = QStringLiteral("maker"), Job = QStringLiteral("job"), State = QStringLiteral("jobstate"),
    Preset = QStringLiteral("makerpreset"), Made = QStringLiteral("madebook"), Folder = QStringLiteral("bookfolder"),
    Wish = QStringLiteral("bookwish");

QStringList ids(const QString &kind);
QVariantMap read(const QString &kind, const QString &id);   // empty if there is none
void write(const QString &kind, const QString &id, const QVariantMap &doc);
void remove(const QString &kind, const QString &id);
bool concerns(const QStringList &syncedKeys);   // one of these is among the documents that just arrived

}
