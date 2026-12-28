// BookTags implementation. The words are the same as in server/read4u/asked.py.
#include "BookTags.h"

#include "abs/AbsClient.h"

#include <QJsonArray>
#include <QJsonObject>

namespace {
const QString kWanted = "make-audiobook", kState = "make-audiobook:state:";
bool ours(const QString &tag) { return tag == kWanted || tag.startsWith(kWanted + ':'); }

void change(AbsClient *abs, const QString &ebook, const std::function<QStringList(const QStringList &)> &f, const BookTags::Done &done)
{
    const auto failed = [done](int status, const QString &) { done(status); };
    abs->getJson("/api/items/" + ebook, [=](const QJsonDocument &doc) {
        const QStringList before = doc.object().value("media").toObject().value("tags").toVariant().toStringList(), after = f(before);
        if (after == before) {
            done(200);
            return;
        }
        abs->patchJson("/api/items/" + ebook + "/media", QJsonDocument(QJsonObject{{"tags", QJsonArray::fromStringList(after)}}),
                       [done](const QJsonDocument &) { done(200); }, failed);
    }, failed);
}
}

QStringList BookTags::without(const QStringList &tags)
{
    QStringList out = tags;
    out.removeIf(ours);
    return out;
}

QStringList BookTags::with(const QStringList &tags, const Ask &ask)
{
    QStringList out = without(tags) << kWanted;
    if (ask.all)
        out << kWanted + ":all";
    if (!ask.audiobook.isEmpty())
        out << kWanted + QString(":continue:%1:%2:%3").arg(ask.audiobook).arg(ask.made).arg(ask.count);
    return out;
}

QVariantMap BookTags::read(const QStringList &tags)
{
    for (const QString &t : tags)
        if (t.startsWith(kState)) {
            const QString text = t.mid(kState.size());
            const QStringList p = text.split(':');
            if (p.first() == "failed")
                return {{"state", "failed"}, {"why", text.mid(7)}};
            return {{"state", p.first()}, {"made", p.value(1).toInt()}, {"files", p.value(1).toInt()}, {"count", p.value(2).toInt()},
                    {"book", p.value(3)}, {"duration", p.value(4).toDouble()}, {"whole", p.value(5).toDouble()}};
        }
    return {{"state", tags.contains(kWanted) ? "asked" : ""}};
}

void BookTags::ask(AbsClient *abs, const QString &ebook, const Ask &ask, const Done &done)
{
    change(abs, ebook, [ask](const QStringList &tags) { return with(tags, ask); }, done);
}

void BookTags::clear(AbsClient *abs, const QString &ebook, const Done &done) { change(abs, ebook, without, done); }

void BookTags::look(AbsClient *abs, const QString &ebook, const std::function<void(int, const QVariantMap &)> &done)
{
    abs->getJson("/api/items/" + ebook, [done](const QJsonDocument &doc) {
        done(200, read(doc.object().value("media").toObject().value("tags").toVariant().toStringList()));
    }, [done](int status, const QString &) { done(status, {}); });
}
