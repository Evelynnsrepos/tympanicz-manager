// EbookReader: opens an item's ebook from Audiobookshelf. EPUBs are unpacked and served to QML
// chapter by chapter as simplified HTML (images extracted to a cache); other formats (PDF, ...)
// open in the system viewer. Remembers the reading position and reports progress to the server.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QVariantList>

class AbsClient;

class EbookReader : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool open READ isOpen NOTIFY bookChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString title READ title NOTIFY bookChanged)
    Q_PROPERTY(QStringList chapters READ chapters NOTIFY bookChanged)    // chapter titles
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
    bool busy() const { return m_busy; }
    QString title() const { return m_title; }
    QStringList chapters() const { return m_titles; }
    int chapter() const { return m_chapter; }
    QString html() const { return m_html; }
    double startFraction() const { return m_startFraction; }
    QString error() const { return m_error; }

    // EPUB helpers, public for tests: spine (chapter file paths in reading order) from OPF xml.
    static QStringList spineFromOpf(const QByteArray &opf, const QString &opfDir);
    static QString simplifyChapter(const QString &xhtml, const QString &chapterDir, const QString &imageRoot);

signals:
    void bookChanged();
    void busyChanged();
    void chapterChanged();
    void errorChanged();

private:
    bool loadEpub(const QString &file);
    void setError(const QString &e);
    void setBusy(bool b);

    AbsClient *m_abs;
    QNetworkAccessManager m_net;
    QString m_itemId, m_title, m_file, m_extractDir, m_html, m_error;
    QStringList m_spine, m_titles;
    int m_chapter = -1;
    double m_startFraction = 0, m_fraction = 0;
    bool m_busy = false;
};
