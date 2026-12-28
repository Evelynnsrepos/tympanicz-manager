// AndroidMedia implementation: JNI calls between MediaRemote/MediaTree (Qt's thread) and the Java class
// MediaBridge (Android's main thread). Everything crosses as text or JSON, and changes thread on the way.
#include "AndroidMedia.h"

#include "MediaRemote.h"
#include "MediaTree.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>

namespace {
constexpr const char *kBridge = "io/github/evelynnsrepos/tympanicz/media/MediaBridge";
constexpr const char *kText = "(Ljava/lang/String;)V", *kTwoTexts = "(Ljava/lang/String;Ljava/lang/String;)V";
QPointer<MediaRemote> s_remote;   // only touched on the Qt thread
QPointer<MediaTree> s_tree;

// Straight to Java: Qt's own runOnAndroidMainThread() holds calls back while the app is in the background.
void tell(const char *method, const QByteArray &json)
{
    QJniObject::callStaticMethod<void>(kBridge, method, kText, QJniObject::fromString(QString::fromUtf8(json)).object<jstring>());
}

void sendChildren(const QString &menu)
{
    if (!s_tree)
        return;
    s_tree->children(menu, [menu](bool ok, const QVariantList &rows) {
        const QByteArray json = ok ? QJsonDocument(QJsonArray::fromVariantList(rows)).toJson(QJsonDocument::Compact) : QByteArray();
        QJniObject::callStaticMethod<void>(kBridge, "childrenReady", kTwoTexts, QJniObject::fromString(menu).object<jstring>(),
                                           QJniObject::fromString(QString::fromUtf8(json)).object<jstring>());
    });
}

// Called by Java on Android's main thread.
void command(JNIEnv *, jclass, jstring jname, jstring jarg)
{
    const QString name = QJniObject(jname).toString(), arg = QJniObject(jarg).toString();
    QMetaObject::invokeMethod(qApp, [name, arg] {
        if (!s_remote || !s_tree)
            return;
        if (name == "children")
            sendChildren(arg);
        else if (name == "playId")
            s_tree->play(arg);
        else if (name == "search")
            s_tree->search(arg);
        else
            s_remote->command(name, arg);
    }, Qt::QueuedConnection);
}
}

void registerAndroidMedia(MediaRemote *remote, MediaTree *tree)
{
    s_remote = remote;
    s_tree = tree;
    const JNINativeMethod natives[] = {{"command", kTwoTexts, reinterpret_cast<void *>(command)}};
    QJniEnvironment env;
    if (!env.registerNativeMethods(kBridge, natives, 1)) {
        qWarning("AndroidMedia: no media controls, MediaBridge is missing");
        return;
    }
    QObject::connect(remote, &MediaRemote::changed, remote, [remote] {
        tell("state", QJsonDocument(QJsonObject::fromVariantMap(remote->state())).toJson(QJsonDocument::Compact));
    });
    QJniObject::callStaticMethod<void>(kBridge, "ready", "()V");
}
