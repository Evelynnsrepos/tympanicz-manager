// EbookReader: opens an item's ebook from Audiobookshelf. EPUBs are unpacked and served to QML
// chapter by chapter as simplified HTML (images extracted to a cache), comics (CBZ, CBR) page by page as
// pictures; other formats (PDF, ...) open in the system viewer. Remembers the reading position, reports progress to the server
// (queued while offline) and resumes from whichever of device / server is newer.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

class AbsClient;

class EbookReader : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool open READ isOpen NOTIFY bookChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString title READ title NOTIFY bookChanged)
    Q_PROPERTY(QStringList chapters READ chapters NOTIFY bookChanged)    // chapter titles
    Q_PROPERTY(QStringList pages READ pages NOTIFY bookChanged)          // a comic's pictures (URLs), one "chapter" each; else empty
    Q_PROPERTY(int chapter READ chapter NOTIFY chapterChanged)
    Q_PROPERTY(QString html READ html NOTIFY chapterChanged)             // current chapter
    Q_PROPERTY(double startFraction READ startFraction NOTIFY chapterChanged)   // scroll position to restore
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    EbookReader(AbsClient *abs, QObject *parent = nullptr);

    Q_INVOKABLE void openItem(const QString &itemId, const QString &title, const QString &format);
    Q_INVOKABLE void close();
    Q_INVOKABLE void goTo(int chapter, double fraction = 0);
    // QML reports how far through the chapter the reader has scrolled (0..1).
    Q_INVOKABLE void savePosition(double fraction);

    bool isOpen() const { return !m_spine.isEmpty(); }
    QString itemId() const { return m_itemId; }
    QString chapterHtml(int index) const;   // simplified HTML of any chapter
    QString language() const { return m_language; }   // of the open EPUB: "en", "de", ...; empty if it doesn't say
    // Local copy of an item's ebook, downloaded into the cache first if needed (empty path on failure, reason in error()).
    void fetch(const QString &itemId, const QString &ext, const std::function<void(const QString &file)> &done);
    bool busy() const { return m_busy > 0 && !m_itemId.isEmpty(); }   // a book is on its way; not once the user closed it
    QString title() const { return m_title; }
    QStringList chapters() const { return m_titles; }
    QStringList pages() const { return m_pages; }
    int chapter() const { return m_chapter; }
    QString html() const { return m_html; }
    double startFraction() const { return m_startFraction; }
    QString error() const { return m_error; }

    // EPUB helpers, public for tests: spine (chapter file paths in reading order) from OPF xml.
    static QStringList spineFromOpf(const QByteArray &opf, const QString &opfDir);
    static QString languageFromOpf(const QByteArray &opf);   // two-letter code from dc:language, or empty
    static QString simplifyChapter(const QString &xhtml, const QString &chapterDir, const QString &imageRoot);
    // Whole-book progress (0..1, what Audiobookshelf stores) <-> chapter + fraction of chapter.
    static double bookProgress(int chapter, double fraction, int chapters);
    static QPair<int, double> positionFromProgress(double progress, int chapters);

signals:
    void bookChanged();
    void busyChanged();
    void chapterChanged();
    void errorChanged();

private:
    void useAccount();
    void download(const QString &itemId, const QString &file, const std::function<void(const QString &)> &done);
    bool loadEpub(const QString &file);
    void openComic(const QString &ext);
    void unpackComic(const QString &file, const QString &dir);
    void showComic(const QString &dir);
    void startReading();        // the book is loaded: go to where the user was
    void setError(const QString &e);
    void setBusy(bool b);
    void resumePosition();      // newest of this device's position and the server's progress
    void pushProgress();        // send ebookProgress; stays pending if the server is unreachable

    AbsClient *m_abs;
    QNetworkAccessManager m_net;
    QString m_itemId, m_title, m_file, m_extractDir, m_html, m_error, m_language;
    QStringList m_spine, m_titles, m_pages;
    int m_chapter = -1;
    double m_startFraction = 0, m_fraction = 0;
    int m_busy = 0;             // downloads and unpacking under way
    QTimer m_pushTimer;         // debounces progress uploads while scrolling
    QString m_unsentKey;        // where m_unsent is kept, one place per login
    QVariantMap m_unsent;       // itemId -> progress fields not yet confirmed by the server (QSettings)
};
