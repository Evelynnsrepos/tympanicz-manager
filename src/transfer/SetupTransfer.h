// SetupTransfer (`Transfer` in QML): sets up one device from another with a QR code. Either device can show the code and
// either way the setup can go; the one with the camera scans. Nothing is sent before both people-side buttons were
// pressed: both screens show the other device's name and the same four digits first.
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <functional>

#include "transfer/DeviceLink.h"
#include "transfer/SecretChannel.h"

class SetupTransfer : public QObject
{
    Q_OBJECT
    // idle, code (shown here), camera, searching (for the other device), confirm (is it the right one?),
    // waiting (for the other one's confirmation), moving, done, failed
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(bool gives READ gives NOTIFY changed)            // the setup goes out from this device
    Q_PROPERTY(QString code READ code NOTIFY changed)           // the QR code as an image address
    Q_PROPERTY(QString otherName READ otherName NOTIFY changed)
    Q_PROPERTY(QString number READ number NOTIFY changed)       // the four digits
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(QStringList got READ got NOTIFY changed)         // what the new device has now
    Q_PROPERTY(QStringList todo READ todo NOTIFY changed)       // and what is still missing there
    Q_PROPERTY(bool canScan READ canScan CONSTANT)

public:
    // What is sent, apart from how (SetupBundle; tests put their own here).
    struct Setup {
        std::function<QJsonArray()> have;
        std::function<void(const QString &device, const QJsonArray &has, std::function<void(const QJsonObject &)>)> collect;
        std::function<QJsonObject(const QJsonObject &bundle, const QString &from)> apply;
    };
    SetupTransfer(Setup setup, const QString &name, QObject *parent = nullptr);

    QString state() const { return m_state; }
    bool gives() const { return m_gives; }
    QString code() const { return m_code; }
    QString codeText() const { return m_codeText; }
    QString otherName() const { return m_other; }
    QString number() const { return m_channel ? m_channel->number() : QString(); }
    QString problem() const { return m_problem; }
    QStringList got() const { return m_got; }
    QStringList todo() const { return m_todo; }
    static bool canScan();

    Q_INVOKABLE void show(bool gives);
    Q_INVOKABLE void openCamera();             // asks for permission first
    Q_INVOKABLE void watch(QObject *sink);     // a VideoOutput's videoSink, while the camera is on
    Q_INVOKABLE void scanned(const QString &text);
    Q_INVOKABLE void confirm();
    Q_INVOKABLE void stop();

signals:
    void changed();
    void received();   // the setup is in place here

private:
    void go(const QString &state, int seconds = 0);   // seconds: until it is given up
    void fail(const QString &problem);
    void linked(SecretChannel *channel);
    void heard(const QJsonObject &message);
    void move();
    void drop();

    Setup m_setup;
    QString m_name;
    DeviceLink m_link;
    SecretChannel *m_channel = nullptr;
    QTimer m_limit;
    QString m_state = QStringLiteral("idle"), m_code, m_codeText, m_other, m_problem;
    QStringList m_got, m_todo;
    QJsonArray m_has;
    bool m_gives = false, m_agreed = false, m_otherAgreed = false;
};
