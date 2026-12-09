#include "game_server.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTextStream>

GameServer::GameServer(QObject *parent) : QObject(parent) {
    loadWorld();
    connect(&server_, &QTcpServer::newConnection, this, &GameServer::acceptConnections);
}

bool GameServer::start(quint16 port) {
    return server_.listen(QHostAddress::Any, port);
}

void GameServer::loadWorld() {
    // The sample map is deliberately stored as data, not hard-coded into commands.
    // Eight rooms form a loop; garden is an optional branch.
    auto room = [this](QString id, QString name, QString description) {
        Room r; r.name = name; r.description = description; rooms_[id] = r;
    };
    room("square", "Village Square", "A stone fountain stands in the centre.");
    room("inn", "Old Inn", "Warm light spills from the inn windows.");
    room("market", "Market", "Stalls sell useful travel supplies.");
    room("forest", "Whispering Forest", "Tall trees block much of the sunlight.");
    room("bridge", "Old Bridge", "A wooden bridge crosses a dark stream.");
    room("cave", "Echo Cave", "You hear water dripping in the darkness.");
    room("tower", "Watch Tower", "The whole valley is visible from here.");
    room("harbour", "Quiet Harbour", "Boats rock gently beside the pier.");
    room("garden", "Hidden Garden", "A peaceful garden lies off the forest path.");

    auto exit = [this](QString from, QString direction, QString to) { rooms_[from].exits[direction] = to; };
    exit("square","north","inn"); exit("inn","south","square");
    exit("square","east","market"); exit("market","west","square");
    exit("market","north","forest"); exit("forest","south","market");
    exit("forest","east","bridge"); exit("bridge","west","forest");
    exit("bridge","south","cave"); exit("cave","north","bridge");
    exit("cave","east","tower"); exit("tower","west","cave");
    exit("tower","south","harbour"); exit("harbour","north","tower");
    exit("harbour","west","square"); // closes the main loop
    exit("forest","north","garden"); exit("garden","south","forest");

    items_["herbs"] = {"herbs","Healing Herbs","A bundle of useful green herbs."};
    items_["bread"] = {"bread","Fresh Bread","A loaf wrapped in cloth."};
    items_["old_key"] = {"old_key","Old Key","A rusty key with a strange mark."};
    items_["crystal"] = {"crystal","Blue Crystal","A glowing crystal."};
    rooms_["forest"].items << "herbs";
    rooms_["market"].items << "bread";
    rooms_["cave"].items << "old_key";
    rooms_["garden"].items << "crystal";

    rooms_["square"].npcs << "guide";
    rooms_["market"].npcs << "merchant";
    rooms_["cave"].npcs << "cave_beast";
    npcRoom_["guide"]="square"; npcRoom_["merchant"]="market"; npcRoom_["cave_beast"]="cave";
    npcDialogue_["guide"] = {"Welcome, traveller. Bring herbs to the inn keeper.", "The forest path leads north."};
    npcDialogue_["merchant"] = {"Take a look around. The bread is fresh."};
    npcDialogue_["cave_beast"] = {"The beast growls and blocks your way."};
    enemyHp_["cave_beast"] = 35;
}

void GameServer::acceptConnections() {
    while (server_.hasPendingConnections()) {
        QTcpSocket *socket = server_.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { readClient(socket); });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket] { removePlayer(socket); socket->deleteLater(); });
        log("INFO", "connection", {{"ip", socket->peerAddress().toString()}});
        send(socket, "OK hello proto=1");
    }
}

void GameServer::readClient(QTcpSocket *socket) {
    // readLine() respects the subject's one-message-per-line framing.
    while (socket->canReadLine()) {
        QString line = QString::fromUtf8(socket->readLine()).trimmed();
        if (!line.isEmpty()) handleLine(socket, line);
    }
}

void GameServer::send(QTcpSocket *socket, const QString &line) {
    if (socket && socket->state() == QAbstractSocket::ConnectedState)
        socket->write((line + "\n").toUtf8());
    log("INFO", "response", {{"message", line}});
}

void GameServer::reply(Player &player, const QString &line) { send(player.socket, line); }

void GameServer::broadcastRoom(const QString &room, const QString &line, QTcpSocket *except) {
    for (auto it = players_.begin(); it != players_.end(); ++it)
        if (it.key() != except && it->room == room) send(it.key(), line);
}
void GameServer::broadcastGlobal(const QString &line) {
    for (auto it = players_.begin(); it != players_.end(); ++it) send(it.key(), line);
}

void GameServer::log(const QString &level, const QString &event, const QJsonObject &details) {
    QJsonObject row = details;
    row["time"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    row["level"] = level; row["event"] = event;
    QFile file("tap-server.jsonl");
    if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        file.write(QJsonDocument(row).toJson(QJsonDocument::Compact) + "\n");
    }
    qInfo().noquote() << QJsonDocument(row).toJson(QJsonDocument::Compact);
}

QString GameServer::findItemId(const QString &text) const {
    QString wanted = text.trimmed();
    for (auto it = items_.cbegin(); it != items_.cend(); ++it)
        if (it.key().compare(wanted, Qt::CaseInsensitive) == 0 ||
            it->name.compare(wanted, Qt::CaseInsensitive) == 0) return it.key();
    return {};
}

void GameServer::handleLine(QTcpSocket *socket, const QString &line) {
    log("INFO", "command", {{"ip", socket->peerAddress().toString()}, {"command", line}});
    // CONNECT is the only command accepted before a player is registered.
    if (!players_.contains(socket)) {
        if (!line.startsWith("CONNECT ", Qt::CaseInsensitive)) { send(socket, "ERR 400 CONNECT required"); return; }
        QString name = line.mid(8).trimmed();
        if (name.isEmpty() || name.contains(' ') || name.size() > 20) { send(socket, "ERR 400 invalid name"); return; }
        for (const Player &p : players_) if (p.name.compare(name, Qt::CaseInsensitive) == 0) {
            send(socket, "ERR 409 name already used"); return;
        }
        Player p; p.name = name; p.socket = socket;
        players_.insert(socket, p);
        send(socket, "OK connected");
        broadcastGlobal("EVT GLOBAL PRESENCE JOIN " + name);
        log("INFO", "player_join", {{"player", name}});
        return;
    }
    Player &p = players_[socket];
    QString command = line.section(' ', 0, 0).toUpper();
    QString argument = line.section(' ', 1).trimmed();
    handleCommand(p, command, argument);
}

void GameServer::showLook(Player &p) {
    const Room &r = rooms_[p.room];
    QJsonObject roomJson{{"id",p.room},{"name",r.name},{"description",r.description}};
    QJsonArray exits, items, npcs, people;
    for (auto it=r.exits.cbegin(); it!=r.exits.cend(); ++it) exits.append(it.key()+":"+it.value());
    for (const QString &id:r.items) items.append(QJsonObject{{"id",id},{"name",items_[id].name}});
    for (const QString &id:r.npcs) npcs.append(id);
    for (const Player &other:players_) if (other.room==p.room) people.append(other.name);
    QJsonObject result{{"room",roomJson},{"exits",exits},{"items",items},{"npcs",npcs},{"players",people}};
    reply(p, "OK " + QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact)));
}

void GameServer::handleCommand(Player &p, const QString &cmd, const QString &arg) {
    if (cmd=="LOOK") { showLook(p); return; }
    if (cmd=="MOVE") {
        QString direction=arg.toLower();
        if (!rooms_[p.room].exits.contains(direction)) { reply(p,"ERR 404 no exit that way"); return; }
        QString old=p.room; p.room=rooms_[old].exits[direction];
        reply(p,"OK room="+p.room);
        broadcastRoom(old,"EVT ROOM PRESENCE LEAVE "+p.name,p.socket);
        broadcastRoom(p.room,"EVT ROOM PRESENCE ENTER "+p.name,p.socket);
        showLook(p); return;
    }
    if (cmd=="CHAT") {
        QString scope=arg.section(' ',0,0).toUpper();
        QString message=arg.section(' ',1).trimmed();
        if (message.isEmpty()) { reply(p,"ERR 400 message required"); return; }
        if (scope=="GLOBAL") broadcastGlobal("EVT GLOBAL CHAT "+p.name+" "+message);
        else if (scope=="ROOM") broadcastRoom(p.room,"EVT ROOM CHAT "+p.name+" "+message);
        else { reply(p,"ERR 400 use CHAT GLOBAL or CHAT ROOM"); return; }
        reply(p,"OK"); return;
    }
    if (cmd=="TAKE") {
        QString id=findItemId(arg); int index=rooms_[p.room].items.indexOf(id);
        if (id.isEmpty() || index<0) { reply(p,"ERR 404 item not here"); return; }
        rooms_[p.room].items.removeAt(index); p.inventory << id;
        reply(p,"OK taken="+id); broadcastRoom(p.room,"EVT ROOM ITEM TAKE "+p.name+" "+id,p.socket);
        log("INFO","item_taken",{{"player",p.name},{"item",id}}); return;
    }
    if (cmd=="DROP") {
        QString id=findItemId(arg);
        if (id.isEmpty() || !p.inventory.contains(id)) { reply(p,"ERR 404 item not carried"); return; }
        p.inventory.removeOne(id); rooms_[p.room].items << id;
        reply(p,"OK dropped="+id); broadcastRoom(p.room,"EVT ROOM ITEM DROP "+p.name+" "+id,p.socket);
        log("INFO","item_dropped",{{"player",p.name},{"item",id}}); return;
    }
    if (cmd=="INVENTORY") {
        QJsonArray a; for (const QString &id:p.inventory) a.append(id);
        reply(p,"OK "+QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact))); return;
    }
    if (cmd=="TALK") {
        QString npc=arg.toLower();
        if (!rooms_[p.room].npcs.contains(npc)) { reply(p,"ERR 404 NPC not here"); return; }
        if (npcDialogue_[npc].isEmpty()) { reply(p,"OK no response"); return; }
        reply(p,"OK "+QString::fromUtf8(QJsonDocument(QJsonObject{{"npc",npc},{"dialogue",npcDialogue_[npc].first()}}).toJson(QJsonDocument::Compact)));
        return;
    }
    if (cmd=="ATTACK") {
        QString npc=arg.toLower();
        if (!rooms_[p.room].npcs.contains(npc) || !enemyHp_.contains(npc)) { reply(p,"ERR 404 enemy not here"); return; }
        int damage=p.defending ? 0 : 10;
        enemyHp_[npc]-=damage;
        QString result=p.name+" hits "+npc+" for "+QString::number(damage)+" damage.";
        if (enemyHp_[npc]<=0) {
            rooms_[p.room].npcs.removeOne(npc); enemyHp_.remove(npc);
            result += " Enemy defeated!";
            questProgress_[p.name].insert("defeated_beast");
        } else {
            int counter= p.defending ? 2 : 8;
            p.hp-=counter;
            result += " The enemy counters for "+QString::number(counter)+".";
        }
        p.defending=false;
        reply(p,"OK "+result); broadcastRoom(p.room,"EVT ROOM COMBAT "+result);
        log("INFO","combat",{{"player",p.name},{"enemy",npc},{"result",result}});
        if (p.hp<=0) { p.hp=50; p.room="square"; reply(p,"EVT COMBAT RESPAWN hp=50 room=square"); }
        return;
    }
    if (cmd=="DEFEND") { p.defending=true; reply(p,"OK defending"); return; }
    if (cmd=="FLEE") {
        p.room="square"; p.defending=false; reply(p,"OK fled room=square"); showLook(p); return;
    }
    if (cmd=="STATUS") { reply(p,"OK "+QString::fromUtf8(QJsonDocument(QJsonObject{{"hp",p.hp},{"room",p.room},{"combat",p.defending?"defending":"ready"}}).toJson(QJsonDocument::Compact))); return; }
    if (cmd=="QUESTS") { reply(p,"OK quests: quest.herbs (bring herbs), quest.beast (defeat cave_beast)"); return; }
    if (cmd=="QUEST") {
        if (arg=="herbs") {
            if (p.inventory.contains("herbs")) { p.inventory.removeOne("herbs"); questProgress_[p.name].insert("herbs_done"); reply(p,"OK quest.herbs completed; reward=20hp"); p.hp=qMin(100,p.hp+20); }
            else reply(p,"OK quest.herbs active; find Healing Herbs in the forest");
        } else if (arg=="beast") reply(p, questProgress_[p.name].contains("defeated_beast") ? "OK quest.beast completed" : "OK quest.beast active; defeat cave_beast");
        else reply(p,"ERR 404 unknown quest");
        log("INFO","quest",{{"player",p.name},{"quest",arg}});
        return;
    }
    if (cmd=="WHO") {
        QJsonArray roomPlayers, all;
        for (const Player &other:players_) { all.append(other.name); if (other.room==p.room) roomPlayers.append(other.name); }
        reply(p,"OK "+QString::fromUtf8(QJsonDocument(QJsonObject{{"room",roomPlayers},{"server",all.size()}}).toJson(QJsonDocument::Compact))); return;
    }
    if (cmd=="GROUP") { reply(p,"OK group feature is not configured; use ROOM chat"); return; }
    if (cmd=="QUIT") { reply(p,"OK bye"); p.socket->disconnectFromHost(); return; }
    reply(p,"ERR 400 unknown command");
}

void GameServer::removePlayer(QTcpSocket *socket) {
    if (!players_.contains(socket)) return;
    QString name=players_[socket].name, room=players_[socket].room;
    // Remove state BEFORE broadcasting the leave event, as required by the subject.
    players_.remove(socket);
    broadcastRoom(room,"EVT ROOM PRESENCE LEAVE "+name);
    broadcastGlobal("EVT GLOBAL PRESENCE LEAVE "+name);
    log("INFO","disconnect",{{"player",name},{"ip",socket->peerAddress().toString()}});
}
