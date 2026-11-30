// LibraryModel, part 2: on-device suggestions. Scores every unstarted item against the items
// you listened to most recently (same series > same author > same narrator > shared genres).
#include "LibraryModel.h"

#include "abs/AbsClient.h"

#include <algorithm>

QVariantList LibraryModel::suggestions(int limit) const
{
    struct Seed { QVariantMap item; qint64 at; };
    QList<Seed> seeds;
    QVariantList fresh;
    for (const QVariant &v : m_all) {
        const QVariantMap item = v.toMap();
        const QVariantMap p = m_abs->progressFor(item.value("id").toString());
        if (p.isEmpty())
            fresh.append(item);
        else
            seeds.append({item, p.value("lastUpdate").toLongLong()});
    }
    std::sort(seeds.begin(), seeds.end(), [](const Seed &a, const Seed &b) { return a.at > b.at; });
    if (seeds.size() > 8)
        seeds = seeds.mid(0, 8);

    struct Scored { QVariantMap item; double score; QString because; };
    QList<Scored> scored;
    for (const QVariant &v : fresh) {
        const QVariantMap item = v.toMap();
        Scored best{item, 0, {}};
        for (int i = 0; i < seeds.size(); ++i) {
            const QVariantMap &seed = seeds[i].item;
            double s = 0;
            auto shared = [&](const char *f) {
                const QStringList a = namesFor(item, f), b = namesFor(seed, f);
                return int(std::count_if(a.begin(), a.end(), [&](const QString &x) { return b.contains(x); }));
            };
            s += 6 * shared("series") + 3 * shared("author") + 1.5 * shared("narrator") + shared("genre");
            s *= 1.0 - i * 0.06;   // more recent listening counts a bit more
            if (s > best.score)
                best = {item, s, field(seed, "title")};
        }
        if (best.score > 0)
            scored.append(best);
    }
    std::sort(scored.begin(), scored.end(), [](const Scored &a, const Scored &b) { return a.score > b.score; });

    QVariantList out;
    for (int i = 0; i < scored.size() && i < limit; ++i)
        out.append(QVariantMap{{"itemId", scored[i].item.value("id")}, {"title", field(scored[i].item, "title")},
                               {"author", field(scored[i].item, "author")},
                               {"reason", tr("Because you listened to %1").arg(scored[i].because)}});
    return out;
}
