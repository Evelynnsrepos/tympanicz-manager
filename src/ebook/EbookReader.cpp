// EbookReader implementation: download + cache (<AppData>/ebooks), EPUB unzip via ZipFile,
// OPF spine/TOC parsing, HTML clean-up for QML rich text, position + progress saving.
#include "EbookReader.h"

#include "abs/AbsClient.h"
#include "ebook/ZipFile.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QXmlStreamReader>

namespace {
QString cacheRoot() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/ebooks"; }
}

EbookReader::EbookReader(AbsClient *abs, QObject *parent) : QObject(parent), m_abs(abs)
{
    QDir().mkpath(cacheRoot());
}

void EbookReader::openItem(const QString &itemId, const QString &title, const QString &format)
{
    close();
    m_itemId = itemId;
    m_title = title;
    const QString ext = format.isEmpty() ? QString("epub") : format.toLower();
    m_file = cacheRoot() + '/' + itemId + '.' + ext;
    auto ready = [this, ext] {
        if (ext != "epub") {   // PDF, MOBI, CBZ...: hand to the system's viewer
            QDesktopServices::openUrl(QUrl::fromLocalFile(m_file));
            return;
        }
        if (loadEpub(m_file)) {
            const QStringList pos = QSettings().value("ebook/" + m_itemId).toString().split(':');
            goTo(pos.value(0).toInt(), pos.value(1).toDouble());
        }
    };
    if (QFile::exists(m_file)) {
        ready();
        return;
    }
    setBusy(true);
    QNetworkReply *reply = m_net.get(QNetworkRequest(QUrl(m_abs->mediaUrl("/api/items/" + itemId + "/ebook"))));
    connect(reply, &QNetworkReply::finished, this, [this, reply, ready] {
        reply->deleteLater();
        setBusy(false);
        if (reply->error() != QNetworkReply::NoError) {
            setError(tr("Could not download the ebook: %1").arg(reply->errorString()));
            return;
        }
        QFile f(m_file);
        if (!f.open(QIODevice::WriteOnly)) {
            setError(tr("Cannot save the ebook"));
            return;
        }
        f.write(reply->readAll());
        f.close();
        ready();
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
        setError(tr("This EPUB could not be opened"));
        return false;
    }
    static const QRegularExpression rootfile(R"re(full-path="([^"]+)")re");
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
        QFile(m_extractDir + "/.done").open(QIODevice::WriteOnly);
    }
    m_spine = spineFromOpf(zip.fileData(opfPath), QFileInfo(opfPath).path());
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
    m_html = chapterHtml(m_chapter);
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
    QSettings().setValue("ebook/" + m_itemId, QString("%1:%2").arg(m_chapter).arg(m_fraction));
}

void EbookReader::close()
{
    if (!m_spine.isEmpty() && m_abs->loggedIn()) {
        // Only the percentage goes to the server; ABS's own reader uses EPUB CFIs for location.
        const double progress = (m_chapter + m_fraction) / m_spine.size();
        m_abs->updateProgress(m_itemId, {}, {{"ebookProgress", progress}}, {});
    }
    m_spine.clear();
    m_titles.clear();
    m_html.clear();
    m_chapter = -1;
    emit bookChanged();
    emit chapterChanged();
}

void EbookReader::setError(const QString &e)
{
    m_error = e;
    emit errorChanged();
}

void EbookReader::setBusy(bool b)
{
    m_busy = b;
    emit busyChanged();
}
