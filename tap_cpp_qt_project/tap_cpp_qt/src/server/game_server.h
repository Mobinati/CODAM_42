#pragma once
#include <QTcpServer>
#include <QTcpSocket>
#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QDateTime>
#include <QUuid>

// Small game server. All sockets are handled by Qt's event loop.
// That keeps the example easy to follow without creating one thread per player.
class GameServer : public QObject {
    Q_OBJECT
public:
    explicit GameServer(QObject *parent = nullptr);
    bool start(quint16 port);

private:
    struct Player {
        QString name;
        QString room = "square";
        int hp = 100;
        bool defending = false;
        QStringList inventory;
        QTcpSocket *socket = nullptr;
        QString groupId;
    };
    struct Item { QString id, name, description; };
    struct Room {
        QString name, description;
        QHash<QString, QString> exits;
        QStringList items;
        QStringList npcs;
    };
    struct Group {
        QString id;
        QString leader;
        QSet<QString> members;
        QSet<QString> invited;
    };    

    QTcpServer server_;
    QHash<QTcpSocket*, Player> players_;
    QHash<QString, Room> rooms_;
    QHash<QString, Item> items_;
    QHash<QString, int> enemyHp_;
    QHash<QString, QString> npcRoom_;
    QHash<QString, QStringList> npcDialogue_;
    QHash<QString, QSet<QString>> questProgress_;
    QHash<QString, int> lastCommandMs_;
    QHash<QString, Group> groups_;
    // void loadWorld();
    bool loadWorld(QString *errorMessage = nullptr);
    bool worldLoaded_ = false;    void acceptConnections();
    void readClient(QTcpSocket *socket);
    void handleLine(QTcpSocket *socket, const QString &line);
    void send(QTcpSocket *socket, const QString &line);
    void reply(Player &player, const QString &line);
    void broadcastRoom(const QString &room, const QString &line, QTcpSocket *except = nullptr);
    void broadcastGlobal(const QString &line);
    void log(const QString &level, const QString &event, const QJsonObject &details = {});
    QString findItemId(const QString &text) const;
    void removePlayer(QTcpSocket *socket);
    void showLook(Player &player);
    void handleCommand(Player &player, const QString &command, const QString &argument);
    void sendError(Player &player, int code, const QString &message);
    void broadcastGroup(const QString &groupId, const QString &line);
};
