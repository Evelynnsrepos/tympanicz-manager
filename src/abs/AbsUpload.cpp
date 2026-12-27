// AbsUpload implementation.
#include "AbsUpload.h"

#include "AbsClient.h"

#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QMimeDatabase>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>

QHttpMultiPart *AbsUpload::form() { return new QHttpMultiPart(QHttpMultiPart::FormDataType); }

void AbsUpload::addField(QHttpMultiPart *form, const QByteArray &name, const QString &value)
{
    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentDispositionHeader, "form-data; name=\"" + name + '"');
    part.setBody(value.toUtf8());
    form->append(part);
}

bool AbsUpload::addFile(QHttpMultiPart *form, const QByteArray &name, const QString &path, const QString &fileName)
{
    auto *f = new QFile(path, form);
    if (!f->open(QIODevice::ReadOnly))
        return false;
    QString there = fileName.isEmpty() ? QFileInfo(path).fileName() : fileName;
    for (const char *sign : {"\"", "\\", "\r", "\n"})   // they would end the header early
        there.replace(QLatin1String(sign), QLatin1String("_"));
    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QByteArray("form-data; name=\"" + name + "\"; filename=\"" + there.toUtf8() + '"'));
    part.setHeader(QNetworkRequest::ContentTypeHeader, QMimeDatabase().mimeTypeForFile(path, QMimeDatabase::MatchExtension).name());
    part.setBodyDevice(f);
    form->append(part);
    return true;
}

QNetworkReply *AbsUpload::send(QNetworkAccessManager *net, const AbsClient *abs, const QString &path, QHttpMultiPart *form, int quietMs,
                               QObject *context, const std::function<void(int, const QByteArray &)> &done)
{
    QNetworkRequest req(QUrl(abs->serverUrl() + path));
    req.setRawHeader("Authorization", "Bearer " + abs->token().toUtf8());
    req.setTransferTimeout(quietMs);
    QNetworkReply *reply = net->post(req, form);
    form->setParent(reply);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, done] {
        reply->deleteLater();
        done(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), reply->readAll());
    });
    return reply;
}
