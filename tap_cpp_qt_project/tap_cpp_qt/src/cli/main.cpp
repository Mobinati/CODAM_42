
#include <QCoreApplication>
#include <QTcpSocket>
#include <QString>

#include <iostream>
#include <string>

//What is QTcpSocket?
//It is an object that represents a TCP network connection. 
//It gives us functions to connect, send data, 
// receive data and disconnect.



// This function reads and displays messages received from the server.
void receiveMessages(QTcpSocket &socket)
{
    // Check whether the socket has a complete line to read.
    while (socket.canReadLine())
    {
        // Read one line from the server.
        // The server sends messages ending with '\n'.
        QByteArray data = socket.readLine();

        // Convert the received bytes into a readable QString.
        QString message = QString::fromUtf8(data).trimmed();

        // Print the message in the terminal.
        std::cout << message.toStdString() << std::endl;
    }
}

int main(int argc, char *argv[])
{
    // 1. Start the Qt application

    // QCoreApplication is needed to use Qt networking.
    // We don't need QApplication because this is a terminal program.
    QCoreApplication app(argc, argv);


    // 2. we choose the server address and port

    // Use the first command-line argument as the server address.
    // If no address is provided, connect to our own computer.
    QString host = "127.0.0.1";

    if (argc > 1)
    {
        host = QString::fromLocal8Bit(argv[1]);
    }

    // use the second argument as the port.
    // if no port is provided, use 4242.
    quint16 port = 4242;

    if (argc > 2)
    {
        port = QString::fromLocal8Bit(argv[2]).toUShort();
    }


    // 3. create the TCP socket

    // The socket is our connection to the game server.
    QTcpSocket socket;


    // 4. connect to the server

    std::cout << "Connecting to " << host.toStdString()
              << " on port " << port << "..." << std::endl;

    // let's ask Qt to connect to the server.
    socket.connectToHost(host, port);

    // Wait until the connection succeeds or fails.
    // 5000 means we wait for a maximum of 5 seconds.
    if (!socket.waitForConnected(5000))
    {
        std::cerr << "Connection failed: "
                  << socket.errorString().toStdString()
                  << std::endl;

        return 1;
    }

    std::cout << "Connected to the server!" << std::endl;


    // 5. Read the server's initial message

    // Wait for the server to send its greeting.
    if (socket.waitForReadyRead(2000))
    {
        receiveMessages(socket);
    }


    // 6. Read commands from the user

    std::string command;

    std::cout << "\nEnter your commands below." << std::endl;
    std::cout << "Example: CONNECT mobina" << std::endl;
    std::cout << "Type QUIT to leave." << std::endl;

    // keep asking for commands while the connection is open.
    while (socket.state() == QAbstractSocket::ConnectedState)
    {
        std::cout << "\n> " << std::flush;

        // wait for the user to type a command and press Enter.
        if (!std::getline(std::cin, command))
        {
            // user closed the terminal input or reached EOF.
            break;
        }

        // Convert the command into bytes and add a newline.
        // the server uses the newline to identify the end of a command.
        QByteArray message = QByteArray::fromStdString(command + "\n");

        // lrt's send the command to the server.
        socket.write(message);

        // wait until Qt has written the data.
        socket.waitForBytesWritten(1000);

        // wait briefly for the server's response.
        //which means that the client isn't continuously listening while the user is typing.
        if (socket.waitForReadyRead(1000))
        {
            // Display all complete messages currently available.
            receiveMessages(socket);
        }

        // If the user typed QUIT, leave the loop.
        if (command == "QUIT")
        {
            break;
        }
    }


    // 7. Close the connection

    std::cout << "\nDisconnecting..." << std::endl;

    // Gracefully close the TCP connection.
    socket.disconnectFromHost();

    std::cout << "Goodbye!" << std::endl;

    return 0;
}
