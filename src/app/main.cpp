// Application entry point: creates the Qt app, the theme engine, and loads the QML UI.
// Module wiring moves into AppContext once there is more than one module (step 2).
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "theme/ThemeEngine.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("Tympanicz");
    app.setOrganizationName("tympanicz");
    app.setDesktopFileName("io.github.evelynnsrepos.tympanicz");
    QQuickStyle::setStyle("Basic"); // fully restyleable controls; colors come from ThemeEngine

    ThemeEngine theme;
    theme.load(":/qt/qml/Tympanicz/themes/default-dark.json");

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("Theme", &theme);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Tympanicz", "Main");
    return app.exec();
}
