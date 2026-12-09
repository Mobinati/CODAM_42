#include <QCoreApplication>
#include <QTcpSocket>
#include <QTextStream>
#include <QTimer>
#include <QHostAddress>
#include <iostream>
#include <thread>
#include <QMetaObject>

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    QString host = argc > 1 ? argv[1] : "127.0.0.1";
    quint16 port = argc > 2 ? QString::fromLocal8Bit(argv[2]).toUShort() : 4242;
    QTcpSocket socket;
    QObject::connect(&socket, &QTcpSocket::connected, [&] {
        std::cout << "Connected. Enter your player name: " << std::flush;
    });
    QObject::connect(&socket, &QTcpSocket::readyRead, [&] {
        while (socket.canReadLine()) {
            QString line=QString::fromUtf8(socket.readLine()).trimmed();
            std::cout << "\n" << line.toStdString() << "\n> " << std::flush;
        }
    });
    QObject::connect(&socket, &QTcpSocket::disconnected, &app, &QCoreApplication::quit);
    socket.connectToHost(host,port);
    if (!socket.waitForConnected(5000)) { std::cerr << "Could not connect: " << socket.errorString().toStdString() << "\n"; return 1; }

    // Input is read on a separate standard C++ thread so network events keep flowing.
    // The socket write is queued back to Qt's event loop.
    QTimer inputPoll;
    QObject::connect(&inputPoll,&QTimer::timeout,[&]{
        // Console input is handled by a dedicated worker below.
    });
    std::thread input([&]{
        std::string line;
        while (std::getline(std::cin,line)) {
            QMetaObject::invokeMethod(&socket,[&socket,line]{
                socket.write(QByteArray::fromStdString(line+"\n"));
            },Qt::QueuedConnection);
        }
    });
    input.detach();
    return app.exec();
}
