// QrScanner implementation: a few pictures a second, read outside the UI thread.
#include "transfer/QrScanner.h"

#include <QCoreApplication>
#include <QImage>
#include <QPointer>
#include <QThreadPool>
#include <QVideoFrame>
#include <QVideoSink>
#include <ReadBarcode.h>

QrScanner::QrScanner(QObject *videoSink) : QObject(videoSink)
{
    if (auto *sink = qobject_cast<QVideoSink *>(videoSink))
        connect(sink, &QVideoSink::videoFrameChanged, this, &QrScanner::look);
}

QString QrScanner::read(const QImage &picture)
{
    QImage grey = picture.convertToFormat(QImage::Format_Grayscale8);
    if (qMax(grey.width(), grey.height()) > 1280)
        grey = grey.scaled(1280, 1280, Qt::KeepAspectRatio);
    if (grey.isNull())
        return {};
    ZXing::ReaderOptions options;
    options.setFormats(ZXing::BarcodeFormat::QRCode);
    const auto code = ZXing::ReadBarcode({grey.constBits(), grey.width(), grey.height(), ZXing::ImageFormat::Lum, int(grey.bytesPerLine())}, options);
    return code.isValid() ? QString::fromStdString(code.text()) : QString();
}

void QrScanner::look(const QVideoFrame &frame)
{
    if (m_busy || (m_last.isValid() && m_last.elapsed() < 200))
        return;
    m_busy = true;
    m_last.start();
    QThreadPool::globalInstance()->start([frame, self = QPointer(this), app = QCoreApplication::instance()] {
        const QString text = read(frame.toImage());
        QMetaObject::invokeMethod(app, [self, text] {   // the scanner may be gone by now
            if (!self)
                return;
            self->m_busy = false;
            if (!text.isEmpty())
                emit self->found(text);
        });
    });
}
