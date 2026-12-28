// BookFolder (QML: BookFolder): a folder on this device with books to make audiobooks of. Lists the PDF, EPUB, Word and
// text files in it and its subfolders that no audiobook was made from yet (`source` in MadeBook's meta.json), and
// looks again when the folder changes. MakePage shows them.
#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

class DownloadManager;

class BookFolder : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString folder READ folder NOTIFY changed)       // empty = none chosen
    Q_PROPERTY(QVariantList books READ books NOTIFY changed)    // [{file (URL), title, format}], by title

public:
    explicit BookFolder(DownloadManager *downloads, QObject *parent = nullptr);

    QString folder() const { return m_folder; }
    QVariantList books() const { return m_books; }
    Q_INVOKABLE void choose(const QUrl &folder);   // an empty one: forget it
    Q_INVOKABLE void look();

signals:
    void changed();

private:
    void sort();   // m_found without those that are made

    DownloadManager *m_downloads;
    QFileSystemWatcher m_watcher;
    QTimer m_soon;
    QString m_folder;
    QStringList m_found;
    QVariantList m_books;
};
