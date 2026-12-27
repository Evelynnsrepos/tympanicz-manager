// FileAdder (QML: AddFiles): takes files dropped on the window, sorts them into audiobooks, ebooks and music
// (FileSorter, TagReader), and sends what the user confirms: books to an Audiobookshelf library, music to the
// music folder of the user's server through tympanicz-fetch. It is the list model of the "Add files" sheet, one row
// per book or album. Rows go up one at a time.
#pragma once

#include <QAbstractListModel>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QUrl>
#include <QVariantList>

#include "FileSorter.h"

class AbsClient;
class FetchClient;
class QNetworkReply;
class TagReader;

class FileAdder : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QStringList kinds READ kinds NOTIFY changed)      // which of audiobook, ebook and music are in the list
    Q_PROPERTY(bool reading READ reading NOTIFY changed)          // looking at the dropped files
    Q_PROPERTY(bool sending READ sending NOTIFY changed)
    Q_PROPERTY(bool canStart READ canStart NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)         // about the last drop, e.g. nothing usable in it
    Q_PROPERTY(bool booksReady READ booksReady NOTIFY changed)    // signed in to a server with a book library
    Q_PROPERTY(bool musicReady READ musicReady NOTIFY changed)    // tympanicz-fetch is connected
    Q_PROPERTY(QVariantList libraries READ libraries NOTIFY changed)
    Q_PROPERTY(QString audiobookLibrary READ audiobookLibrary NOTIFY changed)
    Q_PROPERTY(QString ebookLibrary READ ebookLibrary NOTIFY changed)

public:
    enum Role { KindRole = Qt::UserRole + 1, TitleRole, AuthorRole, FilesRole, ExtrasRole, SizeRole, StateRole, ProgressRole, ErrorRole };

    FileAdder(AbsClient *abs, FetchClient *fetch, QObject *parent = nullptr);
    ~FileAdder() override;

    int rowCount(const QModelIndex & = {}) const override { return int(m_rows.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return int(m_rows.size()); }
    QStringList kinds() const;
    bool reading() const;
    bool sending() const { return m_current >= 0; }
    bool canStart() const;
    QString status() const { return m_status; }
    bool booksReady() const;
    bool musicReady() const;
    QVariantList libraries() const;
    QString audiobookLibrary() const { return libraryFor("audiobook"); }
    QString ebookLibrary() const { return libraryFor("ebook"); }

    // `portalKey`: what a sandboxed (Flatpak) app gets instead of files it can open; empty otherwise.
    Q_INVOKABLE void drop(const QList<QUrl> &urls, const QString &portalKey = {});
    Q_INVOKABLE void setLibrary(const QString &kind, const QString &id);
    Q_INVOKABLE void setKind(int row, const QString &kind);      // audiobook <-> music
    Q_INVOKABLE void setTitle(int row, const QString &title);
    Q_INVOKABLE void setAuthor(int row, const QString &author);
    Q_INVOKABLE void remove(int row);                            // also stops it while it is sent
    Q_INVOKABLE void start();                                    // sends every row that can go, failed ones again
    Q_INVOKABLE void closed();                                   // the sheet closed: forget what isn't being sent

signals:
    void changed();
    void booksAdded();
    void musicAdded();
    void finished(int added, int failed);

private:
    struct Row {
        FileSorter::Group group;
        QString state;        // "" (not sent), waiting, sending, done, failed
        double progress = 0;
        QString error;
        int songsSent = 0;    // music goes file by file, and a retry goes on after the last one
    };
    void sorted(const QList<FileSorter::File> &files);
    bool ready(const Row &row) const;
    QString libraryFor(const QString &kind) const;
    QVariantMap libraryInfo(const QString &id) const;
    void touch(int row);
    void next();
    void sendBook();
    void uploadBook(const QString &library, const QString &folder, const QString &author, const QString &title);
    void sendSong();
    void finish(const QString &error);        // the current row, empty = done
    void watch(QNetworkReply *reply, qint64 before, qint64 total);
    static QString bookError(int status, const QByteArray &body);

    AbsClient *m_abs;
    FetchClient *m_fetch;
    TagReader *m_tags;
    QNetworkAccessManager m_net;
    QPointer<QNetworkReply> m_reply;
    QList<Row> m_rows;
    int m_current = -1;       // row being sent
    int m_run = 0;            // goes up with every row sent or stopped, so late answers are known
    int m_added = 0, m_failed = 0;
    bool m_books = false, m_songs = false;   // what this round added
    bool m_uploadsChecked = false;           // tympanicz-fetch takes files, asked once per round
    bool m_closed = false;
    QString m_status;
};
