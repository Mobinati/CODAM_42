#include "game_server.h"
#include <QCoreApplication>
#include <QDebug>

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    GameServer server;
    const quint16 port = (argc > 1) ? QString::fromLocal8Bit(argv[1]).toUShort() : 4242;
    if (!server.start(port)) {
        qCritical() << "Could not start TAP server on port" << port;
        return 1;
    }
    qInfo() << "TAP server listening on port" << port;
    return app.exec();
}
