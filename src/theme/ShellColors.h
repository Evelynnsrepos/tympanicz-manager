// ShellColors: follows a color file that the desktop shell rewrites when its colors change
// (Noctalia or matugen through our template, pywal/wallust colors.json). Watches the file and
// hands ThemeEngine a fresh set of color tokens each time it changes. Setting: ui/shellColors*.
#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

class QFileSystemWatcher;
class QTimer;

class ShellColors : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)   // Linux/BSD desktops only
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(QString file READ file WRITE setFile NOTIFY changed)
    Q_PROPERTY(QString defaultFile READ defaultFile CONSTANT)   // where our templates write
    Q_PROPERTY(QString pywalFile READ pywalFile CONSTANT)
    Q_PROPERTY(QString status READ status NOTIFY changed)

public:
    explicit ShellColors(QObject *parent = nullptr);

    // Theme color tokens (background, surface, accent, ...) plus "mode" (dark|light), from any
    // supported format: our own keys, Material roles (snake_case or Noctalia's mPrimary style,
    // flat or under "dark"/"light"/"colors"), or pywal ({special, colors: color0..15}).
    // "theme" (a theme's name, file name or path) picks the whole Tympanicz theme; a file with
    // only "theme" switches theme and keeps its colors. Empty when nothing usable is in the file.
    static QVariantMap parse(const QByteArray &json);

    bool available() const;
    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    QString file() const { return m_file; }
    void setFile(const QString &path);
    QString defaultFile() const;
    QString pywalFile() const;
    QString status() const { return m_status; }
    // Tokens to lay over the theme's colors (+ "theme", "mode"); empty when off or nothing usable.
    QVariantMap colors() const { return m_enabled ? m_colors : QVariantMap(); }

signals:
    void changed();          // settings or status
    void colorsChanged();    // the file changed (or following turned on/off)

private:
    void rewatch();
    void reload();

    QFileSystemWatcher *m_watcher;
    QTimer *m_debounce;
    QVariantMap m_colors;
    QString m_file, m_status;
    bool m_enabled = false;
};
