// BookFolder implementation.
#include "BookFolder.h"

#include "downloads/DownloadManager.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QSet>
#include <QSettings>

#include <algorithm>

BookFolder::BookFolder(DownloadManager *downloads, QObject *parent)
    : QObject(parent), m_downloads(downloads), m_folder(QSettings().value("audiobookMaker/folder").toString())
{
    m_soon.setSingleShot(true);
    m_soon.setInterval(1000);   // a file that is being copied changes the folder many times
    connect(&m_soon, &QTimer::timeout, this, &BookFolder::look);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_soon, qOverload<>(&QTimer::start));
    connect(downloads, &DownloadManager::downloadsChanged, this, &BookFolder::sort);
    look();
}

void BookFolder::choose(const QUrl &folder)
{
    m_folder = folder.toLocalFile();
    QSettings().setValue("audiobookMaker/folder", m_folder);
    look();
}

void BookFolder::look()
{
    if (const QStringList before = m_watcher.directories(); !before.isEmpty())
        m_watcher.removePaths(before);
    m_found.clear();
    if (!m_folder.isEmpty()) {
        QStringList folders{m_folder};
        // shortcut: stops after 20,000 entries and reads them in the window's thread; use a thread if a slow network
        // folder makes the app hang.
        QDirIterator it(m_folder, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        for (int seen = 0; seen < 20000 && it.hasNext(); ++seen) {
            const QFileInfo f = it.nextFileInfo();
            static const QSet<QString> kinds{"pdf", "epub", "docx", "txt"};
            if (f.isDir())
                folders.append(f.filePath());
            else if (kinds.contains(f.suffix().toLower()) && f.size() > 0)
                m_found.append(f.filePath());
        }
        if (QFileInfo::exists(m_folder))
            m_watcher.addPaths(folders);
    }
    sort();
}

void BookFolder::sort()
{
    QSet<QString> made;
    for (const QVariant &d : m_downloads->downloads())
        made.insert(d.toMap().value("source").toString());
    m_books.clear();
    for (const QString &path : std::as_const(m_found))
        if (const QFileInfo f(path); !made.contains(path))
            m_books.append(QVariantMap{{"file", QUrl::fromLocalFile(path).toString()}, {"title", f.completeBaseName()},
                                       {"format", f.suffix().toLower()}});
    std::sort(m_books.begin(), m_books.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value("title").toString().localeAwareCompare(b.toMap().value("title").toString()) < 0;
    });
    emit changed();
}
