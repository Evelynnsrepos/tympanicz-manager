// ThemeInstaller: installs a theme from a pasted GitHub (or Gist) link into the user theme folder,
// and updates or removes themes installed that way. The file is data from a stranger: links are
// limited to GitHub, size is capped, and prepare() checks and cleans it. Author guide: docs/THEMES.md.
#pragma once

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

class ThemeInstaller : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)

public:
    explicit ThemeInstaller(QObject *parent = nullptr);

    // Where the theme file behind a GitHub link lives, and the file name it gets here.
    // A link to a repository or folder means the theme.json in it. Invalid link: empty url.
    struct Source { QUrl url; QString file, repo; };
    static Source parseLink(const QString &link);
    // Checks a downloaded theme and makes it self-contained: readable name, missing core colors
    // filled in, image path made absolute, "source" set for updates. Empty when it isn't a theme.
    static QJsonObject prepare(const QByteArray &json, const Source &from, const QString &link);

    // The link a theme file was installed from; empty for built-in, saved and imported themes.
    static QString sourceOf(const QString &path);

    Q_INVOKABLE void install(const QString &link);
    Q_INVOKABLE void update(const QString &path);   // fetch an installed theme again from its source
    Q_INVOKABLE void remove(const QString &path);   // only themes that came from a link

    bool busy() const { return m_busy; }
    QString status() const { return m_status; }
    void setStatus(const QString &s, bool busy = false);

signals:
    void changed();
    void installed(const QString &path, const QString &image, bool isUpdate);
    void removed(const QString &path);

private:
    void fetch(const QString &link, bool isUpdate);

    QNetworkAccessManager m_net;
    QString m_status;
    bool m_busy = false;
};
