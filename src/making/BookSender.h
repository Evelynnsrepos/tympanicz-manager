// BookSender: puts one ebook file of this device on the user's Audiobookshelf server and finds the item the server
// makes of it, so that another device can get it there. One that was sent before is found again, not sent twice.
#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <QVariantMap>

class AbsClient;

class BookSender : public QObject
{
    Q_OBJECT

public:
    explicit BookSender(AbsClient *abs, QObject *parent = nullptr) : QObject(parent), m_abs(abs) {}
    void send(const QUrl &file, const QString &name);

signals:
    void sent(const QString &itemId, const QString &title, const QString &format);
    void failed(const QString &why);

private:
    struct Book { QString path, title, format, library, folder; };
    void upload(const Book &book);
    void find(const Book &book, int attempt);

    AbsClient *m_abs;
    QNetworkAccessManager m_net;
};
