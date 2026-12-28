// tympanicz-sync entry point: parses options, opens the database, and either prints a new
// invite code or serves the API over plain HTTP (put a TLS reverse proxy in front).
#include "Api.h"
#include "Store.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QHttpServer>
#include <QTcpServer>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName("tympanicz-sync");

    QCommandLineParser cli;
    cli.setApplicationDescription("Self-hosted account and sync server for Tympanicz.");
    cli.addHelpOption();
    const QCommandLineOption dataOpt("data", "Folder for the database.", "dir",
                                     qEnvironmentVariable("TYMPANICZ_SYNC_DATA", "data"));
    const QCommandLineOption portOpt("port", "TCP port.", "port", "8787");
    const QCommandLineOption hostOpt("listen", "Address to listen on.", "address", "127.0.0.1");
    const QCommandLineOption inviteOpt("create-invite", "Print a new one-time invite code and exit.");
    cli.addOptions({dataOpt, portOpt, hostOpt, inviteOpt});
    cli.process(app);

    const QString dir = cli.value(dataOpt);
    QDir().mkpath(dir);
    Store store;
    if (!store.open(QDir(dir).filePath("tympanicz-sync.sqlite"))) {
        qCritical("Cannot open database: %s", qPrintable(store.lastError()));
        return 1;
    }
    if (cli.isSet(inviteOpt)) {
        printf("%s\n", qPrintable(store.createInvite()));
        return 0;
    }

    QHttpServer server;
    Api api(store);
    api.setAccountsService(QUrl(qEnvironmentVariable("ACCOUNTS_URL")), qEnvironmentVariable("ACCOUNTS_TOKEN"));
    api.install(server);
    auto *tcp = new QTcpServer(&server);
    if (!tcp->listen(QHostAddress(cli.value(hostOpt)), cli.value(portOpt).toUShort()) || !server.bind(tcp)) {
        qCritical("Cannot listen on %s:%s", qPrintable(cli.value(hostOpt)), qPrintable(cli.value(portOpt)));
        return 1;
    }
    qInfo("tympanicz-sync listening on %s:%d", qPrintable(cli.value(hostOpt)), tcp->serverPort());
    return app.exec();
}
