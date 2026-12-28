// EbookReader implementation: download + cache (<AppData>/ebooks), EPUB unzip via ZipFile,
// OPF spine/TOC parsing, HTML clean-up for QML rich text, comics as page pictures, position + progress saving.
#include "EbookReader.h"

#include "abs/AbsClient.h"
#include "core/ZipFile.h"
#include "ebook/ComicBook.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>
#include <QUrl>
#include <QXmlStreamReader>

#include <memory>

namespace {
QString cacheRoot() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/ebooks"; }

// Unpacked comics take a lot of room, so only the ones read last stay. Each has a marker file, touched on opening.
constexpr int kComicsKept = 5;
constexpr char kComicMarker[] = "/.comic";

bool touchComic(const QString &dir)
{
    QFile marker(dir + kComicMarker);
    return marker.open(QIODevice::WriteOnly) && marker.write("1") == 1;
}

void dropOldComics()
{
    QMultiMap<QDateTime, QString> comics;
    for (const QFileInfo &d : QDir(cacheRoot()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (const QFileInfo marker(d.filePath() + kComicMarker); marker.exists())
            comics.insert(marker.lastModified(), d.filePath());
    while (comics.size() > kComicsKept)
        QDir(comics.take(comics.firstKey())).removeRecursively();
}
}

EbookReader::EbookReader(AbsClient *abs, QObject *parent) : QObject(parent), m_abs(abs)
{
    QDir().mkpath(cacheRoot());
    for (const QFileInfo &d : QDir(cacheRoot()).entryInfoList({"*.part"}, QDir::Dirs))   // the app was closed while unpacking
        QDir(d.filePath()).removeRecursively();
    useAccount();
    connect(m_abs, &AbsClient::aboutToSwitch, this, &EbookReader::close);
    connect(m_abs, &AbsClient::sessionChanged, this, &EbookReader::useAccount);
    m_pushTimer.setSingleShot(true);
    m_pushTimer.setInterval(5000);
    connect(&m_pushTimer, &QTimer::timeout, this, &EbookReader::pushProgress);
    connect(m_abs, &AbsClient::onlineChanged, this, [this] { if (m_abs->online()) pushProgress(); });
}

// Positions waiting to be sent, one list per login. An older version's single list goes to the first one.
void EbookReader::useAccount()
{
    m_unsentKey = "ebookUnsentBy/" + QString::fromLatin1(m_abs->accountId().toUtf8().toHex());
    QSettings s;
    m_unsent = s.value(m_unsentKey).toMap();
    if (s.contains("ebookUnsent") && !m_abs->accountId().isEmpty()) {
        m_unsent.insert(s.value("ebookUnsent").toMap());
        s.remove("ebookUnsent");
        s.setValue(m_unsentKey, m_unsent);
    }
}

double EbookReader::bookProgress(int chapter, double fraction, int chapters)
{
    return chapters > 0 ? qBound(0.0, (chapter + qBound(0.0, fraction, 1.0)) / chapters, 1.0) : 0.0;
}

QPair<int, double> EbookReader::positionFromProgress(double progress, int chapters)
{
    if (chapters <= 0)
        return {0, 0.0};
    const double at = qBound(0.0, progress, 1.0) * chapters;
    const int chapter = qMin(int(at), chapters - 1);
    return {chapter, qBound(0.0, at - chapter, 1.0)};
}

void EbookReader::resumePosition()
{
    // Local format: "chapter:fraction:savedAtMs" (older builds wrote no timestamp).
    const QStringList pos = QSettings().value("ebook/" + m_itemId).toString().split(':');
    int chapter = pos.value(0).toInt();
    double fraction = pos.value(1).toDouble();
    const qint64 localAt = pos.value(2).toLongLong();
    // Reading on another device or in the Audiobookshelf web app moves the server's progress.
    const QVariantMap server = m_abs->progressFor(m_itemId);
    const double serverProgress = server.value("ebookProgress").toDouble();
    const bool unsentHere = m_unsent.contains(m_itemId);
    if (serverProgress > 0 && !unsentHere && server.value("lastUpdate").toLongLong() > localAt
        && qAbs(serverProgress - bookProgress(chapter, fraction, m_spine.size())) > 0.001) {
        const auto p = m_pages.isEmpty() ? positionFromProgress(serverProgress, m_spine.size())
                                         : QPair<int, double>(qRound(serverProgress * m_spine.size()), 0);   // whole pages
        chapter = p.first;
        fraction = p.second;
    }
    goTo(chapter, fraction);
}

void EbookReader::pushProgress()
{
    if (!m_abs->loggedIn() || !m_abs->online())
        return;
    for (auto it = m_unsent.cbegin(); it != m_unsent.cend(); ++it) {
        const QString itemId = it.key();
        // Older versions kept only the number.
        const QVariantMap progress = it.value().canConvert<QVariantMap>() ? it.value().toMap()
                                                                          : QVariantMap{{"ebookProgress", it.value().toDouble()}};
        m_abs->updateProgress(itemId, {}, progress, [this, itemId, sent = it.value(), key = m_unsentKey](int status) {
            // Only drop it if no newer position was queued meanwhile.
            if (status == 200 && key == m_unsentKey && m_unsent.value(itemId) == sent) {
                m_unsent.remove(itemId);
                QSettings().setValue(m_unsentKey, m_unsent);
            }
        });
    }
}

void EbookReader::openItem(const QString &itemId, const QString &title, const QString &format)
{
    close();
    m_itemId = itemId;
    m_title = title;
    setError({});
    const QString ext = format.isEmpty() ? QString("epub") : format.toLower();
    if (ComicBook::isComic(ext)) {
        openComic(ext);
        return;
    }
    fetch(itemId, ext, [this, itemId, ext](const QString &file) {
        if (file.isEmpty() || m_itemId != itemId)
            return;
        m_file = file;
        if (ext != "epub") {   // PDF, MOBI...: hand to the system's viewer
            QDesktopServices::openUrl(QUrl::fromLocalFile(m_file));
            return;
        }
        if (loadEpub(m_file))
            startReading();
    });
}

void EbookReader::startReading()
{
    m_abs->fetchProgress(m_itemId, {}, [this, itemId = m_itemId] { if (m_itemId == itemId && isOpen()) resumePosition(); });
}

void EbookReader::openComic(const QString &ext)
{
    const QString dir = cacheRoot() + '/' + m_itemId;
    if (QFile::exists(dir + kComicMarker)) {
        showComic(dir);
        return;
    }
    fetch(m_itemId, ext, [this, itemId = m_itemId, dir](const QString &file) {
        if (!file.isEmpty() && m_itemId == itemId)
            unpackComic(file, dir);
    });
}

// Off the main thread: a comic is easily 200 MB.
void EbookReader::unpackComic(const QString &file, const QString &dir)
{
    setBusy(true);
    const auto error = std::make_shared<QString>();
    QThread *thread = QThread::create([file, dir, error] {
        QTemporaryDir part(dir + "-XXXXXX.part");   // the real name only once it is complete
        *error = part.isValid() ? ComicBook::unpack(file, part.path()) : tr("Cannot save the ebook");
        if (!QFile::exists(dir + kComicMarker))
            QDir(dir).removeRecursively();   // an EPUB this item had before
        if (error->isEmpty() && touchComic(part.path()) && QDir().rename(part.path(), dir))
            part.setAutoRemove(false);
        if (file.startsWith(cacheRoot() + '/'))
            QFile::remove(file);   // the pages are enough, and a damaged file is fetched again; Downloads has its own copy
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    connect(thread, &QThread::finished, this, [this, itemId = m_itemId, dir, error] {
        const auto idle = qScopeGuard([this] { setBusy(false); });   // after the comic is open, see download()
        if (m_itemId != itemId)
            return;
        if (QFile::exists(dir + kComicMarker))
            showComic(dir);
        else
            setError(error->isEmpty() ? tr("Cannot save the ebook") : *error);
    });
    thread->start();
}

void EbookReader::showComic(const QString &dir)
{
    touchComic(dir);
    dropOldComics();
    m_language.clear();
    m_spine = ComicBook::pages(dir);
    for (int i = 0; i < m_spine.size(); ++i) {
        m_titles.append(tr("Page %1").arg(i + 1));
        m_pages.append(QUrl::fromLocalFile(m_spine[i]).toString(QUrl::FullyEncoded));
    }
    emit bookChanged();
    startReading();
}

void EbookReader::fetch(const QString &itemId, const QString &ext, const std::function<void(const QString &)> &done)
{
    const QString file = cacheRoot() + '/' + itemId + '.' + ext;
    // One kept with DownloadManager (media/<item>/ebook.<ext>) comes first: it is there offline.
    for (const QString &f : {QFileInfo(cacheRoot()).path() + "/media/" + itemId + "/ebook." + ext, file})
        if (QFile::exists(f)) {
            done(f);
            return;
        }
    setBusy(true);
    m_abs->freshToken([=] { download(itemId, file, done); });
}

void EbookReader::download(const QString &itemId, const QString &file, const std::function<void(const QString &)> &done)
{
    QNetworkRequest req(QUrl(m_abs->mediaUrl("/api/items/" + itemId + "/ebook")));
    req.setTransferTimeout(30000);
    QNetworkReply *reply = m_net.get(req);
    const auto f = std::make_shared<QSaveFile>(file);
    f->open(QIODevice::WriteOnly);
    connect(reply, &QNetworkReply::readyRead, this, [reply, f] { if (f->isOpen()) f->write(reply->readAll()); });
    connect(reply, &QNetworkReply::finished, this, [this, reply, f, file, done] {
        reply->deleteLater();
        // Only after done(): the reader view closes when nothing is open or busy, so there must be no gap.
        const auto idle = qScopeGuard([this] { setBusy(false); });
        if (reply->error() != QNetworkReply::NoError) {
            setError(tr("Could not download the ebook: %1").arg(reply->errorString()));
            done({});
            return;
        }
        if (!f->isOpen() || f->write(reply->readAll()) < 0 || !f->commit()) {   // commit also fails after a failed write
            setError(tr("Cannot save the ebook"));
            done({});
            return;
        }
        done(file);
    });
}

QStringList EbookReader::spineFromOpf(const QByteArray &opf, const QString &opfDir)
{
    QHash<QString, QString> manifest;   // id -> href
    QStringList idrefs;
    QXmlStreamReader xml(opf);
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement)
            continue;
        if (xml.name() == QLatin1String("item"))
            manifest.insert(xml.attributes().value("id").toString(), xml.attributes().value("href").toString());
        else if (xml.name() == QLatin1String("itemref"))
            idrefs.append(xml.attributes().value("idref").toString());
    }
    QStringList spine;
    for (const QString &id : idrefs)
        if (manifest.contains(id))
            spine.append(QDir::cleanPath(opfDir + '/' + QUrl::fromPercentEncoding(manifest[id].toUtf8())));
    return spine;
}

QString EbookReader::languageFromOpf(const QByteArray &opf)
{
    static const QRegularExpression tag(R"(<dc:language[^>]*>\s*([A-Za-z]+))");
    const QString code = tag.match(QString::fromUtf8(opf)).captured(1);   // "de-AT", "ger" and "deu" are all "de"
    return QLocale::languageToCode(QLocale::codeToLanguage(code), QLocale::ISO639Part1);
}

QString EbookReader::simplifyChapter(const QString &xhtml, const QString &chapterDir, const QString &imageRoot)
{
    QString h = xhtml;
    static const QRegularExpression head(R"(<head[\s\S]*?</head>)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression junk(R"(<(script|style)[\s\S]*?</\1>|<\?xml[^>]*>|<!DOCTYPE[^>]*>)",
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression img(R"re((<(?:img|image)\b[^>]*?(?:src|xlink:href)=")([^"]+)")re",
                                        QRegularExpression::CaseInsensitiveOption);
    h.remove(head);
    h.remove(junk);
    // Point images at the extracted files.
    QString out;
    qsizetype last = 0;
    auto it = img.globalMatch(h);
    while (it.hasNext()) {
        const auto m = it.next();
        out += h.mid(last, m.capturedStart(2) - last);
        const QString path = QDir::cleanPath(chapterDir + '/' + QUrl::fromPercentEncoding(m.captured(2).toUtf8()));
        out += QUrl::fromLocalFile(imageRoot + '/' + path).toString();
        last = m.capturedEnd(2);
    }
    out += h.mid(last);
    out.replace("<image", "<img").replace("xlink:href=", "src=");   // SVG covers -> plain images
    return out;
}

bool EbookReader::loadEpub(const QString &file)
{
    ZipFile zip(file);
    if (!zip.isReadable()) {
        QFile::remove(file);   // damaged: fetch it again next time
        setError(tr("This EPUB could not be opened"));
        return false;
    }
    static const QRegularExpression rootfile(R"re(full-path=["']([^"']+))re");
    const QString opfPath = rootfile.match(QString::fromUtf8(zip.fileData("META-INF/container.xml"))).captured(1);
    if (opfPath.isEmpty()) {
        setError(tr("This EPUB has no table of contents"));
        return false;
    }
    m_extractDir = cacheRoot() + '/' + m_itemId;
    if (!QFile::exists(m_extractDir + "/.done")) {   // extract once, then reuse
        QDir(m_extractDir).removeRecursively();
        if (!zip.extractAll(m_extractDir)) {
            setError(tr("Could not unpack the EPUB"));
            return false;
        }
        if (QFile done(m_extractDir + "/.done"); !done.open(QIODevice::WriteOnly))
            qWarning("Cannot mark %s as unpacked", qUtf8Printable(m_extractDir));
    }
    const QByteArray opf = zip.fileData(opfPath);
    m_spine = spineFromOpf(opf, QFileInfo(opfPath).path());
    m_language = languageFromOpf(opf);
    m_titles.clear();
    static const QRegularExpression heading(R"(<(?:h1|h2|title)[^>]*>([\s\S]*?)</)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tags("<[^>]+>");
    for (int i = 0; i < m_spine.size(); ++i) {
        QString t = heading.match(QString::fromUtf8(zip.fileData(m_spine[i]))).captured(1);
        t = t.remove(tags).simplified();
        m_titles.append(t.isEmpty() ? tr("Section %1").arg(i + 1) : t);
    }
    emit bookChanged();
    return !m_spine.isEmpty();
}

void EbookReader::goTo(int chapter, double fraction)
{
    if (m_spine.isEmpty())
        return;
    m_chapter = qBound(0, chapter, int(m_spine.size()) - 1);
    m_html = m_pages.isEmpty() ? chapterHtml(m_chapter) : QString();
    if (!m_pages.isEmpty())
        fraction = m_chapter == m_spine.size() - 1 ? 1 : 0;   // seeing the last page finishes a comic
    m_startFraction = fraction;
    m_fraction = fraction;
    emit chapterChanged();
    savePosition(fraction);
}

QString EbookReader::chapterHtml(int index) const
{
    QFile f(m_extractDir + '/' + m_spine.value(index));
    return index >= 0 && index < m_spine.size() && f.open(QIODevice::ReadOnly)
               ? simplifyChapter(QString::fromUtf8(f.readAll()), QFileInfo(m_spine[index]).path(), m_extractDir)
               : tr("<p>Missing chapter</p>");
}

void EbookReader::savePosition(double fraction)
{
    if (m_spine.isEmpty())
        return;
    m_fraction = qBound(0.0, fraction, 1.0);
    QSettings().setValue("ebook/" + m_itemId, QString("%1:%2:%3").arg(m_chapter).arg(m_fraction)
                                                  .arg(QDateTime::currentMSecsSinceEpoch()));
    QVariantMap progress{{"ebookProgress", bookProgress(m_chapter, m_fraction, m_spine.size())}};
    if (!m_pages.isEmpty())
        progress.insert("ebookLocation", QString::number(m_chapter + 1));   // where Audiobookshelf's own comic reader goes on
    m_unsent.insert(m_itemId, progress);
    QSettings().setValue(m_unsentKey, m_unsent);
    m_pushTimer.start();
}

void EbookReader::close()
{
    // Only the percentage goes to the server; ABS's own reader uses EPUB CFIs for location.
    m_pushTimer.stop();
    pushProgress();
    m_spine.clear();
    m_titles.clear();
    m_pages.clear();
    m_itemId.clear();   // a download still running must not open the book again
    m_html.clear();
    m_chapter = -1;
    emit bookChanged();
    emit busyChanged();
    emit chapterChanged();
}

void EbookReader::setError(const QString &e)
{
    m_error = e;
    emit errorChanged();
}

void EbookReader::setBusy(bool b)
{
    m_busy += b ? 1 : -1;
    emit busyChanged();
}
