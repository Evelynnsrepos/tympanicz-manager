// QrScanner: looks for a QR code in the camera's pictures (ZXing). Built where TYMPANICZ_SCANNER is on: Android.
// Lives as long as the video sink it watches.
#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QObject>

class QVideoFrame;

class QrScanner : public QObject
{
    Q_OBJECT
public:
    explicit QrScanner(QObject *videoSink);
    static QString read(const QImage &picture);   // the text of a QR code in it, or empty

signals:
    void found(const QString &text);

private:
    void look(const QVideoFrame &frame);
    QElapsedTimer m_last;
    bool m_busy = false;
};
