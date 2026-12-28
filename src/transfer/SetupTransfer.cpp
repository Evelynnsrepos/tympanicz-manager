// SetupTransfer implementation. Messages: hello {name}, ok {has} when the button is pressed, then setup {…} from the
// giving device once both said ok, and done {got, todo} from the other.
#include "transfer/SetupTransfer.h"
#include "transfer/QrCode.h"
#ifdef TYMPANICZ_SCANNER
#include "transfer/QrScanner.h"
#endif

#include <QBuffer>
#include <QCoreApplication>
#include <QPointer>
#if QT_CONFIG(permissions)
#include <QPermissions>
#endif

namespace {
constexpr int kCodeSeconds = 180, kAnswerSeconds = 120;
QStringList lines(const QJsonValue &v)
{
    QStringList out;
    for (const QJsonValue &line : v.toArray())
        out.append(line.toString().left(400));
    return out;
}
}

SetupTransfer::SetupTransfer(Setup setup, const QString &name, QObject *parent)
    : QObject(parent), m_setup(std::move(setup)), m_name(name)
{
    connect(&m_link, &DeviceLink::linked, this, &SetupTransfer::linked);
    connect(&m_link, &DeviceLink::failed, this, [this] {
        fail(tr("Can't reach the other device. Both have to be in the same home network (or both in Tailscale), and the code has to be open there. "
                "If a VPN such as Mullvad runs on one of them, turn on \"Local network sharing\" in it. If a firewall is in the way, open TCP port %1 on the computer.")
                 .arg(DeviceLink::kPort));
    });
    m_limit.setSingleShot(true);
    connect(&m_limit, &QTimer::timeout, this, [this] {
        fail(m_state == "code" ? tr("The code was open for %1 minutes and is no longer valid. Show a new one.").arg(kCodeSeconds / 60)
                               : tr("The other device didn't answer in time. Nothing more will be sent."));
    });
}

bool SetupTransfer::canScan()
{
#ifdef TYMPANICZ_SCANNER
    return true;
#else
    return false;
#endif
}

void SetupTransfer::go(const QString &state, int seconds)
{
    m_state = state;
    if (state != "code")
        m_code.clear();
    seconds ? m_limit.start(seconds * 1000) : m_limit.stop();
    emit changed();
}

void SetupTransfer::drop()
{
    m_link.stop();
    if (SecretChannel *c = std::exchange(m_channel, nullptr)) {
        c->disconnect(this);
        c->close();
    }
    m_agreed = m_otherAgreed = false;
    m_codeText.clear();
}

void SetupTransfer::stop()
{
    drop();
    m_other.clear();
    m_problem.clear();
    m_got.clear();
    m_todo.clear();
    go("idle");
}

void SetupTransfer::fail(const QString &problem)
{
    drop();
    m_problem = problem;
    go("failed");
}

void SetupTransfer::show(bool gives)
{
    stop();
    m_gives = gives;
    const QByteArray text = m_link.show(gives);
    if (text.isEmpty())
        return fail(tr("This device isn't in a home network. Connect it to your Wi-Fi or router first."));
    QByteArray png;
    QBuffer out(&png);
    QrCode::draw(text).save(&out, "PNG");
    m_codeText = QString::fromLatin1(text);
    m_code = "data:image/png;base64," + QString::fromLatin1(png.toBase64());
    go("code", kCodeSeconds);
}

void SetupTransfer::openCamera()
{
    stop();
#if QT_CONFIG(permissions)
    const auto status = qApp->checkPermission(QCameraPermission{});
    if (status == Qt::PermissionStatus::Undetermined) {
        qApp->requestPermission(QCameraPermission{}, this, [this](const QPermission &p) {
            p.status() == Qt::PermissionStatus::Granted ? go("camera")
                                                        : fail(tr("Scanning needs the camera. Allow it for Tympanicz in your phone's settings under Apps."));
        });
        return;
    }
    if (status == Qt::PermissionStatus::Denied)
        return fail(tr("Scanning needs the camera. Allow it for Tympanicz in your phone's settings under Apps."));
#endif
    go("camera");
}

void SetupTransfer::watch(QObject *sink)
{
#ifdef TYMPANICZ_SCANNER
    connect(new QrScanner(sink), &QrScanner::found, this, &SetupTransfer::scanned);
#else
    Q_UNUSED(sink)
#endif
}

void SetupTransfer::scanned(const QString &text)
{
    if (m_state != "camera" || !m_link.scan(text))   // some other code in view: keep looking
        return;
    m_gives = !m_link.shownGives();
    go("searching");
}

void SetupTransfer::linked(SecretChannel *channel)
{
    m_channel = channel;
    channel->setParent(this);
    connect(channel, &SecretChannel::message, this, &SetupTransfer::heard);
    connect(channel, &SecretChannel::closed, this, [this, channel] {
        channel->deleteLater();
        m_channel = nullptr;
        if (m_state != "done")
            fail(tr("The other device ended the connection."));
    });
    m_codeText.clear();
    channel->send({{"type", "hello"}, {"name", m_name}});
}

void SetupTransfer::heard(const QJsonObject &message)
{
    const QString type = message.value("type").toString();
    if (type == "hello" && m_other.isEmpty()) {
        m_other = message.value("name").toString().simplified().left(60);
        if (m_other.isEmpty())
            m_other = tr("Unnamed device");
        go("confirm", kAnswerSeconds);
    } else if (type == "ok" && !m_otherAgreed) {
        m_otherAgreed = true;
        m_has = message.value("has").toArray();
        move();
    } else if (type == "setup" && m_state == "moving" && !m_gives) {   // only after this device's own button
        const QJsonObject result = m_setup.apply(message.value("setup").toObject(), m_channel->peer());
        m_got = lines(result.value("got"));
        m_todo = lines(result.value("todo"));
        m_channel->send({{"type", "done"}, {"got", result.value("got")}, {"todo", result.value("todo")}});
        drop();
        go("done");
        emit received();
    } else if (type == "done" && m_state == "moving" && m_gives) {
        m_got = lines(message.value("got"));
        m_todo = lines(message.value("todo"));
        drop();
        go("done");
    }
}

void SetupTransfer::confirm()
{
    if (m_state != "confirm")
        return;
    m_agreed = true;
    m_channel->send({{"type", "ok"}, {"has", m_gives ? QJsonArray() : m_setup.have()}});
    go("waiting", kAnswerSeconds);
    move();
}

void SetupTransfer::move()
{
    if (!m_agreed || !m_otherAgreed)
        return;
    go("moving", kAnswerSeconds);
    if (m_gives)
        m_setup.collect(m_other, m_has, [this, channel = QPointer(m_channel)](const QJsonObject &setup) {
            if (channel && channel == m_channel)   // still the same transfer
                channel->send({{"type", "setup"}, {"setup", setup}});
        });
}
