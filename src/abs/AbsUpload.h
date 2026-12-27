// AbsUpload: the multipart form that Audiobookshelf's upload routes take, and sending it. Used by ShelfUploader
// (books made here) and FileAdder (files the user drops on the window).
#pragma once

#include <QByteArray>
#include <QString>
#include <functional>

class AbsClient;
class QHttpMultiPart;
class QNetworkAccessManager;
class QNetworkReply;
class QObject;

namespace AbsUpload
{
QHttpMultiPart *form();
void addField(QHttpMultiPart *form, const QByteArray &name, const QString &value);
// False if the file can't be read. `fileName` is its name on the server, when that is not its own.
bool addFile(QHttpMultiPart *form, const QByteArray &name, const QString &path, const QString &fileName = {});
// Takes the form over. `quietMs`: gives up after this long without any progress. done gets status 0 if there was no answer.
QNetworkReply *send(QNetworkAccessManager *net, const AbsClient *abs, const QString &path, QHttpMultiPart *form, int quietMs,
                    QObject *context, const std::function<void(int status, const QByteArray &body)> &done);
}
