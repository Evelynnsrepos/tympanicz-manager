// Application entry point: creates the Qt app and AppContext (which builds all modules),
// exposes them to QML and loads the UI.
#include <QApplication>  // widgets app: needed for the system tray menu
#include <QFontDatabase>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "app/AppContext.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("Tympanicz");
    app.setOrganizationName("tympanicz");
    app.setDesktopFileName("io.github.evelynnsrepos.tympanicz");
    // Bundled display faces (SIL OFL, see fonts/OFL-*.txt) so themes can use them on every platform.
    for (const char *f : {"SofiaSansExtraCondensed-Regular", "SofiaSansExtraCondensed-SemiBold",
                          "SofiaSansExtraCondensed-Bold", "LeagueGothicCondensed-Regular",
                          "ArchivoExpanded-Medium", "ArchivoExpanded-ExtraBold", "ArchivoExpanded-Black",
                          "ArchivoExpandedUnderscore-ExtraBold", "ArchivoExpandedUnderscore-Black",
                          "SpaceMono-Regular", "SpaceMono-Bold"})
        QFontDatabase::addApplicationFont(QStringLiteral(":/qt/qml/Tympanicz/fonts/%1.ttf").arg(QLatin1String(f)));
    QQuickStyle::setStyle("Basic"); // fully restyleable controls; colors come from ThemeEngine

    AppContext context;
    QQmlApplicationEngine engine;
    context.expose(engine.rootContext());
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Tympanicz", "Main");
    return app.exec();
}
