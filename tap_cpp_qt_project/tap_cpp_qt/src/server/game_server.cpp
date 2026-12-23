
#include "game_server.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QDebug>


// CONSTRUCTOR

GameServer::GameServer(QObject *parent) : QObject(parent)
{
    QString errorMessage;

    // Load and validate the world before accepting connections.
    worldLoaded_ = loadWorld(&errorMessage);

    if (!worldLoaded_)
    {
        qCritical().noquote()
            << "Could not load game world:" << errorMessage;
    }

    connect(
        &server_,
        &QTcpServer::newConnection,
        this,
        &GameServer::acceptConnections
    );
}



// ==============================================
// START THE TCP SERVER

bool GameServer::start(quint16 port)
{
    // Do not start if the world could not be loaded.
    if (!worldLoaded_)
    {
        qCritical() << "Server startup cancelled: world is not loaded.";
        return false;
    }

    return server_.listen(QHostAddress::Any, port);
}


// ==============================================
// LOAD AND VALIDATE THE GAME WORLD

bool GameServer::loadWorld(QString *errorMessage)
{
    // Build the path relative to the executable.
    // CMake will copy world.json into the build/data directory.
    const QString filePath =
        QCoreApplication::applicationDirPath() + "/data/world.json";

    QFile file(filePath);

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        if (errorMessage)
            *errorMessage = "Cannot open " + filePath + ": " + file.errorString();

        return false;
    }

    // Parse the JSON document.
    QJsonParseError parseError;
    const QJsonDocument document =
        QJsonDocument::fromJson(file.readAll(), &parseError);

    if (parseError.error != QJsonParseError::NoError)
    {
        if (errorMessage)
        {
            *errorMessage =
                "Invalid JSON at byte " +
                QString::number(parseError.offset) +
                ": " + parseError.errorString();
        }

        return false;
    }

    if (!document.isObject())
    {
        if (errorMessage)
            *errorMessage = "The root of world.json must be a JSON object.";

        return false;
    }

    const QJsonObject root = document.object();

    // All three top-level sections must be arrays.
    if (!root.value("rooms").isArray() ||
        !root.value("items").isArray() ||
        !root.value("npcs").isArray())
    {
        if (errorMessage)
            *errorMessage = "world.json must contain rooms, items and npcs arrays.";

        return false;
    }

    // Build temporary containers.
    // The live world is only replaced after every validation succeeds.
    QHash<QString, Room> newRooms;
    QHash<QString, Item> newItems;
    QHash<QString, int> newEnemyHp;
    QHash<QString, QString> newNpcRoom;
    QHash<QString, QStringList> newNpcDialogue;

    auto fail = [errorMessage](const QString &message)
    {
        if (errorMessage)
            *errorMessage = message;

        return false;
    };

    auto readRequiredString = [](const QJsonObject &object,
                                 const QString &key,
                                 QString &value)
    {
        const QJsonValue jsonValue = object.value(key);

        if (!jsonValue.isString())
            return false;

        value = jsonValue.toString().trimmed();
        return !value.isEmpty();
    };

    // ------------------------------------------
    // LOAD ROOMS

    const QJsonArray roomArray = root.value("rooms").toArray();

    if (roomArray.isEmpty())
        return fail("The world must contain at least one room.");

    for (const QJsonValue &value : roomArray)
    {
        if (!value.isObject())
            return fail("Every room entry must be a JSON object.");

        const QJsonObject object = value.toObject();

        QString id;
        QString name;
        QString description;

        if (!readRequiredString(object, "id", id) ||
            !readRequiredString(object, "name", name) ||
            !readRequiredString(object, "description", description))
        {
            return fail("Every room needs a non-empty id, name and description.");
        }

        if (newRooms.contains(id))
            return fail("Duplicate room ID: " + id);

        if (!object.value("exits").isObject() ||
            !object.value("items").isArray() ||
            !object.value("npcs").isArray())
        {
            return fail("Room " + id +
                        " must have exits object, items array and npcs array.");
        }

        Room room;
        room.name = name;
        room.description = description;

        // Read exits. Their destination references are checked later,
        // after every room has been loaded.
        const QJsonObject exits = object.value("exits").toObject();

        for (auto it = exits.begin(); it != exits.end(); ++it)
        {
            const QString direction = it.key().trimmed().toLower();

            if (direction.isEmpty() || !it.value().isString())
                return fail("Invalid exit in room " + id);

            const QString destination = it.value().toString().trimmed();

            if (destination.isEmpty())
                return fail("Empty exit destination in room " + id);

            if (room.exits.contains(direction))
                return fail("Duplicate exit direction in room " + id);

            room.exits.insert(direction, destination);
        }

        // Read item IDs placed in this room.
        const QJsonArray roomItems = object.value("items").toArray();

        for (const QJsonValue &itemValue : roomItems)
        {
            if (!itemValue.isString() ||
                itemValue.toString().trimmed().isEmpty())
            {
                return fail("Invalid item ID in room " + id);
            }

            room.items.append(itemValue.toString().trimmed());
        }

        // Read NPC IDs placed in this room.
        const QJsonArray roomNpcs = object.value("npcs").toArray();

        for (const QJsonValue &npcValue : roomNpcs)
        {
            if (!npcValue.isString() ||
                npcValue.toString().trimmed().isEmpty())
            {
                return fail("Invalid NPC ID in room " + id);
            }

            room.npcs.append(npcValue.toString().trimmed());
        }

        newRooms.insert(id, room);
    }

    if (!newRooms.contains("square"))
        return fail("The starting room 'square' is missing.");

    // ------------------------------------------
    // LOAD ITEM DEFINITIONS

    const QJsonArray itemArray = root.value("items").toArray();

    for (const QJsonValue &value : itemArray)
    {
        if (!value.isObject())
            return fail("Every item entry must be a JSON object.");

        const QJsonObject object = value.toObject();

        QString id;
        QString name;
        QString description;

        if (!readRequiredString(object, "id", id) ||
            !readRequiredString(object, "name", name) ||
            !readRequiredString(object, "description", description))
        {
            return fail("Every item needs a non-empty id, name and description.");
        }

        if (newItems.contains(id))
            return fail("Duplicate item ID: " + id);

        newItems.insert(id, Item{id, name, description});
    }

    // ------------------------------------------
    // LOAD NPC DEFINITIONS

    const QJsonArray npcArray = root.value("npcs").toArray();

    for (const QJsonValue &value : npcArray)
    {
        if (!value.isObject())
            return fail("Every NPC entry must be a JSON object.");

        const QJsonObject object = value.toObject();

        QString id;

        if (!readRequiredString(object, "id", id))
            return fail("Every NPC needs a non-empty id.");

        if (newNpcDialogue.contains(id))
            return fail("Duplicate NPC ID: " + id);

        if (!object.value("dialogue").isArray())
            return fail("NPC " + id + " must have a dialogue array.");

        QStringList dialogue;
        const QJsonArray dialogueArray = object.value("dialogue").toArray();

        for (const QJsonValue &line : dialogueArray)
        {
            if (!line.isString() || line.toString().trimmed().isEmpty())
                return fail("NPC " + id + " has an invalid dialogue line.");

            dialogue.append(line.toString());
        }

        newNpcDialogue.insert(id, dialogue);

        // enemy_hp is optional. If present, this NPC is an enemy.
        if (object.contains("enemy_hp"))
        {
            const QJsonValue hpValue = object.value("enemy_hp");

            if (!hpValue.isDouble() ||
                hpValue.toInt() <= 0 ||
                hpValue.toDouble() != hpValue.toInt())
            {
                return fail("NPC " + id + " has an invalid enemy_hp value.");
            }

            newEnemyHp.insert(id, hpValue.toInt());
        }
    }

    // ------------------------------------------
    // VALIDATE REFERENCES BETWEEN WORLD OBJECTS

    QSet<QString> placedNpcs;

    for (auto roomIt = newRooms.begin(); roomIt != newRooms.end(); ++roomIt)
    {
        const QString roomId = roomIt.key();
        const Room &room = roomIt.value();

        // Every exit must lead to an existing room.
        for (auto exitIt = room.exits.begin();
             exitIt != room.exits.end(); ++exitIt)
        {
            if (!newRooms.contains(exitIt.value()))
            {
                return fail("Room " + roomId +
                            " has an exit to unknown room " + exitIt.value());
            }
        }

        // Every placed item must have a definition.
        for (const QString &itemId : room.items)
        {
            if (!newItems.contains(itemId))
            {
                return fail("Room " + roomId +
                            " refers to unknown item " + itemId);
            }
        }

        // Every placed NPC must have a definition and may only
        // appear in one room.
        for (const QString &npcId : room.npcs)
        {
            if (!newNpcDialogue.contains(npcId))
            {
                return fail("Room " + roomId +
                            " refers to unknown NPC " + npcId);
            }

            if (placedNpcs.contains(npcId))
                return fail("NPC " + npcId + " is placed in more than one room.");

            placedNpcs.insert(npcId);
            newNpcRoom.insert(npcId, roomId);
        }
    }

    // Every NPC definition must be placed in a room.
    for (auto npcIt = newNpcDialogue.begin();
         npcIt != newNpcDialogue.end(); ++npcIt)
    {
        if (!placedNpcs.contains(npcIt.key()))
            return fail("NPC " + npcIt.key() + " is not placed in any room.");
    }

    // ------------------------------------------
    // COMMIT THE VALIDATED WORLD

    // Replace the live world only after all checks pass.
    rooms_ = newRooms;
    items_ = newItems;
    enemyHp_ = newEnemyHp;
    npcRoom_ = newNpcRoom;
    npcDialogue_ = newNpcDialogue;

    qInfo() << "Loaded world:"
            << rooms_.size() << "rooms,"
            << items_.size() << "items,"
            << npcDialogue_.size() << "NPCs.";

    return true;
}

// ================================================
// ACCEPT NEW CLIENT CONNECTIONS

// This function is called when the server receives
// the newConnection signal from QTcpServer.
void GameServer::acceptConnections()
{
    // There may be multiple clients waiting to be accepted.
    // Keep accepting connections until none are left.
    while (server_.hasPendingConnections())
    {
        // Accept the next waiting connection.
        //
        // Each client gets its own QTcpSocket.
        // The socket represents the TCP connection to that client.
        QTcpSocket *socket = server_.nextPendingConnection();


        // ---------------------------------------------
        // HANDLE INCOMING DATA FROM THIS CLIENT

        // Connect this socket's readyRead signal to readClient().
        //
        // readyRead is emitted when data arrives from this client.
        //
        // The lambda captures:
        // this   = the current GameServer object.
        // socket = the particular client's socket.
        //
        // This allows the server to know which client sent data.
        connect(
            socket,
            &QTcpSocket::readyRead,
            this,
            [this, socket] {
                readClient(socket);
            }
        );


        // ----------------------------------------------
        // HANDLE CLIENT DISCONNECTION

        // Connect the disconnected signal to a cleanup function.
        //
        // When this client disconnects:
        // 1. Remove its player data from the game.
        // 2. Schedule its socket for deletion.
        connect(
            socket,
            &QTcpSocket::disconnected,
            this,
            [this, socket] {
                removePlayer(socket);

                // deleteLater() asks Qt to delete the socket
                // when it is safe to do so.
                socket->deleteLater();
            }
        );


        // ----------------------------
        // LOG THE CONNECTION

        // peerAddress() returns the remote client's IP address.
        // toString() converts the address into readable text.
        log(
            "INFO",
            "connection",
            {{"ip", socket->peerAddress().toString()}}
        );


        // Send an initial message to the newly connected client.
        //
        // This tells the client that the server is available
        // and that protocol version 1 is being used.
        send(socket, "OK hello proto=1");
    }
}


// =================================================
// READ DATA FROM A CLIENT

// This function reads complete command lines from one client.
void GameServer::readClient(QTcpSocket *socket)
{
    // The communication protocol uses one message per line.
    //
    // canReadLine() checks whether a complete line ending
    // with a newline character is available.
    //
    // Keep reading while complete lines are available.
    while (socket->canReadLine())
    {
        // Read one line of bytes from the socket.
        QByteArray data = socket->readLine();

        // Convert the received UTF-8 bytes into a QString.
        //
        // trimmed() removes whitespace from the beginning
        // and end of the string, including the newline.
        QString line = QString::fromUtf8(data).trimmed();

        // Ignore empty messages.
        // If the line contains a command, process it.
        if (!line.isEmpty())
        {
            handleLine(socket, line);
        }
    }
}


// =====================================\=================
// SEND A MESSAGE TO ONE CLIENT

// Send one line of text through a client's TCP socket.
void GameServer::send(QTcpSocket *socket, const QString &line)
{
    // Check that the socket pointer is valid.
    //
    // Also check that the socket is currently connected.
    if (socket && socket->state() == QAbstractSocket::ConnectedState)
    {
        // Add a newline to mark the end of the message.
        //
        // toUtf8() converts the QString into bytes,
        // because TCP sockets send bytes rather than QString objects.
        socket->write((line + "\n").toUtf8());
    }

    // Record the outgoing message in the server log.
    log("INFO", "response", {{"message", line}});
}


// ======================================
// REPLY TO A PLAYER


// This is a helper function for sending a response to a Player.
//
// Instead of asking the caller to provide a socket,
// we use the socket already stored inside the Player object.
void GameServer::reply(Player &player, const QString &line)
{
    // Send the message to this player's socket.
    send(player.socket, line);
}

void GameServer::sendError(
    Player &player,
    int code,
    const QString &message
)
{
    QString response =
        "ERR " + QString::number(code) + " " + message;

    reply(player, response);

    log(
        "WARN",
        "protocol_error",
        {
            {"player", player.name},
            {"code", code},
            {"message", message}
        }
    );
}
// ============================================
// BROADCAST A MESSAGE TO PLAYERS IN ONE ROOM

// Send a message to every player in a particular room.
//
// except is an optional socket to exclude from the broadcast.
// This is useful when the sender should not receive their own event.
void GameServer::broadcastRoom(
    const QString &room,
    const QString &line,
    QTcpSocket *except
)
{
    // Iterate through all registered players.
    //
    // players_ stores:
    // socket -> Player
    //
    // begin() points to the first element.
    // end() represents the position after the last element.
    for (auto it = players_.begin(); it != players_.end(); ++it)
    {
        // it.key() gives the socket.
        // it->room gives the room of the Player object.
        //
        // First condition:
        // Do not send to the excluded socket.
        //
        // Second condition:
        // Only send to players who are in the requested room.
        if (it.key() != except && it->room == room)
        {
            // Send the message to this player's socket.
            send(it.key(), line);
        }
    }
}


// ===============================================
// BROADCAST A MESSAGE TO ALL PLAYERS

// Send a message to every registered player,
// regardless of which room they are in.
void GameServer::broadcastGlobal(const QString &line)
{
    // Iterate through all registered players.
    for (auto it = players_.begin(); it != players_.end(); ++it)
    {
        // Send the message to each player's socket.
        send(it.key(), line);
    }
}

void GameServer::broadcastGroup(
    const QString &groupId,
    const QString &line
)
{
    for (auto it = players_.begin(); it != players_.end(); ++it)
    {
        if (it->groupId == groupId)
        {
            send(it.key(), line);
        }
    }
}
// =====================================
// WRITE SERVER LOGS

// Save information about server events.
//
// level   = severity level, for example INFO.
// event   = type of event, for example connection or command.
// details = additional information about the event.
void GameServer::log(
    const QString &level,
    const QString &event,
    const QJsonObject &details
)
{
    // Start with the additional details provided by the caller.
    QJsonObject row = details;

    // Add the current date and time in UTC.
    //
    // currentDateTimeUtc() gets the current UTC time.
    // ISODateWithMs formats it as an ISO date/time string
    // including milliseconds.
    row["time"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);

    // Add the severity level.
    row["level"] = level;

    // Add the event name.
    row["event"] = event;


    // ---------------------------------------------------
    // WRITE THE EVENT TO A FILE

    // Create a QFile object representing the server log file.
    QFile file("tap-server.jsonl");

    // Open the file with the following modes:
    //
    // WriteOnly = open for writing.
    // Append    = add new content at the end of the file.
    // Text      = treat the file as a text file.
    if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
    {
        // Convert the JSON object into compact JSON text.
        //
        // Compact removes unnecessary spaces and formatting.
        //
        // Add a newline so every event occupies one separate line.
        file.write(
            QJsonDocument(row).toJson(QJsonDocument::Compact) + "\n"
        );
    }


    // ---------------------------------------------
    // ALSO PRINT THE EVENT THROUGH QT LOGGING

    // qInfo() sends an informational message to Qt's logging system.
    //
    // noquote() avoids adding quotation marks around the output.
    qInfo().noquote() << QJsonDocument(row).toJson(QJsonDocument::Compact);
}


// ==============================
// FIND AN ITEM BY ID OR DISPLAY NAME

// Search for an item using either its internal ID
// or its display name.
//
// Return the internal ID if a match is found.
// Return an empty QString if no match exists.
//
// const at the end means this function does not modify
// the GameServer object through its members.
QString GameServer::findItemId(const QString &text) const
{
    // Remove whitespace from the beginning and end of the input.
    QString wanted = text.trimmed();

    // Iterate through all item definitions.
    //
    // cbegin() and cend() provide constant iterators.
    // This function only reads items_; it does not modify it.
    for (auto it = items_.cbegin(); it != items_.cend(); ++it)
    {
        // Compare the input with the internal item ID.
        //
        // Also compare the input with the item's display name.
        //
        // Qt::CaseInsensitive means uppercase and lowercase
        // letters are treated as equivalent.
        //
        // compare() returns 0 when the two strings match.
        if (
            it.key().compare(wanted, Qt::CaseInsensitive) == 0 ||
            it->name.compare(wanted, Qt::CaseInsensitive) == 0
        )
        {
            // Return the internal ID of the matching item.
            return it.key();
        }
    }

    // No item was found.
    // {} returns an empty QString.
    return {};
}


// ==================================
// PROCESS ONE INCOMING COMMAND LINE

// This function receives a complete line from a client.
//
// It first checks whether the client has registered using CONNECT.
// If the client is registered, it separates the command and argument
// and sends them to handleCommand().
void GameServer::handleLine(QTcpSocket *socket, const QString &line)
{
    // Log the incoming command and the client's IP address.
    log(
        "INFO",
        "command",
        {
            {"ip", socket->peerAddress().toString()},
            {"command", line}
        }
    );


    // ---------------------------------------
    // CHECK WHETHER THE CLIENT HAS REGISTERED

    // players_ uses the socket as its key.
    //
    // contains(socket) checks whether this socket is already
    // associated with a registered Player.
    //
    // If it is not registered, the client must send CONNECT first.
    if (!players_.contains(socket))
    {
        // CONNECT is the only command accepted before registration.
        //
        // startsWith() checks whether the line begins with CONNECT.
        // CaseInsensitive allows different letter capitalisation.
        if (!line.startsWith("CONNECT ", Qt::CaseInsensitive))
        {
            send(socket, "ERR 400 CONNECT required");
            return;
        }


        // -----------------------------------
        // EXTRACT AND VALIDATE THE PLAYER NAME

        // mid(8) extracts the text starting at character index 8.
        //
        // "CONNECT " has 8 characters, so this extracts the name.
        //
        // trimmed() removes unnecessary surrounding whitespace.
        QString name = line.mid(8).trimmed();

        // Validate the name.
        //
        // Reject the name if:
        // - it is empty;
        // - it contains a space;
        // - it is longer than 20 characters.
        if (name.isEmpty() || name.contains(' ') || name.size() > 20)
        {
            send(socket, "ERR 400 invalid name");
            return;
        }


        // ----------------------=------------------------
        // CHECK WHETHER THE NAME IS ALREADY IN USE

        // Go through all registered players.
        for (const Player &p : players_)
        {
            // Compare the existing player's name with the new name.
            //
            // CaseInsensitive means "Mobina" and "mobina"
            // are treated as the same name.
            if (p.name.compare(name, Qt::CaseInsensitive) == 0)
            {
                send(socket, "ERR 201 NAME_IN_USE");
                return;
            }
        }


        // --------------------------------------------
        // REGISTER THE NEW PLAYER

        // Create a new Player object.
        Player p;

        // Store the chosen player name.
        p.name = name;

        // Associate this player with the client's socket.
        p.socket = socket;

        // Insert the player into players_.
        //
        // The socket is the key.
        // The Player object is the value.
        players_.insert(socket, p);

        // Confirm that the player has successfully connected.
        send(socket, "OK connected");

        // Notify every connected player that someone joined.
        broadcastGlobal("EVT GLOBAL PRESENCE JOIN " + name);

        // Record the successful registration in the log.
        log("INFO", "player_join", {{"player", name}});

        // Stop here because the CONNECT command has been processed.
        return;
    }


    // ------------------------------------------
    // PROCESS COMMANDS FROM AN ALREADY REGISTERED PLAYER

    // Retrieve the Player object associated with this socket.
    //
    // The & means p is a reference to the actual Player object
    // stored in players_, not a separate copy.
    Player &p = players_[socket];

    // Extract the command from the first section of the line.
    //
    // section(' ', 0, 0) means:
    // Split the string around spaces and take the first section.
    //
    // toUpper() converts the command to uppercase.
    QString command = line.section(' ', 0, 0).toUpper();

    // Extract everything after the first space.
    // This becomes the command argument.
    //
    // Example:
    // "MOVE north" -> "north"
    // "CHAT ROOM hello" -> "ROOM hello"
    QString argument = line.section(' ', 1).trimmed();

    // Pass the player, command and argument to the main command handler.
    handleCommand(p, command, argument);
}


// ==========================================
// SHOW THE PLAYER'S CURRENT ROOM

// Build a JSON response containing information about the player's room.
void GameServer::showLook(Player &p)
{
    // Find the room where the player is currently located.
    //
    // const Room & means we access the existing Room object
    // by reference and do not intend to modify it here.
    const Room &r = rooms_[p.room];

    // Create a JSON object containing the basic room information.
    QJsonObject roomJson{
        {"id", p.room},
        {"name", r.name},
        {"description", r.description}
    };

    // Create separate JSON arrays for:
    // - exits;
    // - items;
    // - NPCs;
    // - players in the same room.
    QJsonArray exits;
    QJsonArray items;
    QJsonArray npcs;
    QJsonArray people;


    // --------------------------------------
    // ADD ROOM EXITS

    // Iterate through the exits of the current room.
    for (auto it = r.exits.cbegin(); it != r.exits.cend(); ++it)
    {
        // it.key() is the direction.
        // it.value() is the destination room ID.
        //
        // Add the exit as text in the format:
        // direction:destination
        //
        // Example: north:inn
        exits.append(it.key() + ":" + it.value());
    }


    // -------------------------------------------------
    // ADD ROOM ITEMS

    // Go through all item IDs currently in this room.
    for (const QString &id : r.items)
    {
        // Add a JSON object for each item.
        //
        // Include its internal ID and display name.
        items.append(
            QJsonObject{
                {"id", id},
                {"name", items_[id].name}
            }
        );
    }


    // ------------------------------------
    // ADD ROOM NPCs

    // Go through the NPC IDs in the room.
    for (const QString &id : r.npcs)
    {
        // Add each NPC ID to the JSON array.
        npcs.append(id);
    }


    // ------------------------------------------------------
    // ADD OTHER PLAYERS IN THE SAME ROOM

    // Iterate through all registered players.
    for (const Player &other : players_)
    {
        // Only include players whose current room
        // matches the room of the player requesting LOOK.
        if (other.room == p.room)
        {
            people.append(other.name);
        }
    }


    // -----------------------------------------------------
    // COMBINE THE ROOM INFORMATION

    // Create one JSON object containing all room information.
    QJsonObject result{
        {"room", roomJson},
        {"exits", exits},
        {"items", items},
        {"npcs", npcs},
        {"players", people}
    };

    // Convert the JSON object into compact JSON text.
    //
    // fromUtf8() converts the JSON bytes into a QString.
    //
    // Add the OK prefix to indicate a successful response.
    // Send the result to the player.
    reply(
        p,
        "OK " + QString::fromUtf8(
            QJsonDocument(result).toJson(QJsonDocument::Compact)
        )
    );
}


// ====================
// HANDLE GAME COMMANDS

// This is the main game command handler.
//
// p   = the player who sent the command.
// cmd = the command name, such as MOVE or CHAT.
// arg = the argument, such as north or hello.
//
// The function checks which command was received,
// performs the appropriate game logic and sends a response.
void GameServer::handleCommand(
    Player &p,
    const QString &cmd,
    const QString &arg
)
{
    // ----------------------------------------------------
    // LOOK COMMAND

    // Display information about the player's current room.
    if (cmd == "LOOK")
    {
        showLook(p);
        return;
    }


    // --------------------------------------------------
    // MOVE COMMAND

    if (cmd == "MOVE")
    {
        // Convert the requested direction to lowercase.
        // This makes direction matching case-insensitive.
        QString direction = arg.toLower();

        // Check whether the current room has an exit
        // in the requested direction.
        if (!rooms_[p.room].exits.contains(direction))
        {
            reply(p, "ERR 301 NO_EXIT");
            return;
        }

        // Save the player's previous room.
        //
        // We need this value later to notify the other players
        // in the room that the player is leaving.
        QString old = p.room;

        // Update the player's current room.
        //
        // Look up the destination room using the old room
        // and the requested direction.
        p.room = rooms_[old].exits[direction];

        // Confirm the new room ID to the player.
        reply(p, "OK room=" + p.room);

        // Notify the other players in the old room
        // that this player has left.
        //
        // The player's own socket is excluded.
        broadcastRoom(
            old,
            "EVT ROOM PRESENCE LEAVE " + p.name,
            p.socket
        );

        // Notify the other players in the new room
        // that this player has arrived.
        //
        // Again, exclude the moving player's socket.
        broadcastRoom(
            p.room,
            "EVT ROOM PRESENCE ENTER " + p.name,
            p.socket
        );

        // Show the player the information about the new room.
        showLook(p);

        return;
    }


    // ------------------------------------------------
    // CHAT COMMAND

    if (cmd == "CHAT")
    {
        // Extract the first word of the argument.
        //
        // It should be GLOBAL or ROOM.
        QString scope = arg.section(' ', 0, 0).toUpper();

        // Extract the actual message after the scope.
        //
        // Example:
        // "ROOM hello everyone" -> "hello everyone"
        QString message = arg.section(' ', 1).trimmed();

        // Check that the message is not empty.
        if (message.isEmpty())
        {
            reply(p, "ERR 400 message required");
            return;
        }

        // If the scope is GLOBAL, send the message to everyone.

        if (scope == "GLOBAL")
        {
            broadcastGlobal(
                "EVT GLOBAL CHAT " + p.name + " " + message
            );
        }
        else if (scope == "ROOM")
        {
            broadcastRoom(
                p.room,
                "EVT ROOM CHAT " + p.name + " " + message
            );
        }
        else if (scope == "GROUP")
        {
            if (p.groupId.isEmpty())
            {
                sendError(p, 401, "NOT_IN_GROUP");
                return;
            }

            broadcastGroup(
                p.groupId,
                "EVT GROUP CHAT " + p.name + " " + message
            );
        }
        else
        {
            sendError(p, 400, "INVALID_CHAT_SCOPE");
            return;
        }

        // Confirm that the message was accepted.
        reply(p, "OK");

        return;
    }


    // --------------------------------------------------------
    // TAKE COMMAND

    if (cmd == "TAKE")
    {
        // Find the internal ID of the requested item.
        //
        // The user can enter either the ID or display name.
        QString id = findItemId(arg);

        // Find the item's position in the current room's item list.
        //
        // indexOf() returns the position if found.
        // It returns a negative value if the item is not present.
        int index = rooms_[p.room].items.indexOf(id);

        // Reject the command if:
        // - the item does not exist;
        // - the item is not in the current room.
        if (id.isEmpty() || index < 0)
        {
            reply(p, "ERR 404 ITEM_NOT_FOUND");
            return;
        }

        // Remove the item from the current room.
        rooms_[p.room].items.removeAt(index);

        // Add the item ID to the player's inventory.
        // The << operator appends an element to the list.
        p.inventory << id;

        // Confirm that the item was picked up.
        reply(p, "OK taken=" + id);

        // Notify other players in the same room.
        // The player who picked up the item is excluded.
        broadcastRoom(
            p.room,
            "EVT ROOM ITEM TAKE " + p.name + " " + id,
            p.socket
        );

        // Record the pickup in the server log.
        log(
            "INFO",
            "item_taken",
            {{"player", p.name}, {"item", id}}
        );

        return;
    }


    // --------------------------------------
    // DROP COMMAND

    if (cmd == "DROP")
    {
        // Find the internal ID of the requested item.
        QString id = findItemId(arg);

        // Check that the item exists and is in the player's inventory.
        if (id.isEmpty() || !p.inventory.contains(id))
        {
            reply(p, "ERR 404 ITEM_NOT_IN_INVENTORY");
            return;
        }

        // Remove the item from the player's inventory.
        p.inventory.removeOne(id);

        // Add the item to the current room's item list.
        rooms_[p.room].items << id;

        // Confirm that the item was dropped.
        reply(p, "OK dropped=" + id);

        // Notify the other players in the room.
        // The player who dropped the item is excluded.
        broadcastRoom(
            p.room,
            "EVT ROOM ITEM DROP " + p.name + " " + id,
            p.socket
        );

        // Record the drop in the server log.
        log(
            "INFO",
            "item_dropped",
            {{"player", p.name}, {"item", id}}
        );

        return;
    }


    // ----------------------------------
    // INVENTORY COMMAND

    if (cmd == "INVENTORY")
    {
        // Create a JSON array to hold the player's inventory.
        QJsonArray a;

        // Go through every item ID in the inventory.
        for (const QString &id : p.inventory)
        {
            // Add each item ID to the JSON array.
            a.append(id);
        }

        // Convert the JSON array into compact JSON text
        // and send it to the player.
        reply(
            p,
            "OK " + QString::fromUtf8(
                QJsonDocument(a).toJson(QJsonDocument::Compact)
            )
        );

        return;
    }


    // --------------------------
    // TALK COMMAND

    if (cmd == "TALK")
    {
        // Convert the requested NPC ID to lowercase.
        QString npc = arg.toLower();

        // Check whether this NPC exists in the current room.
        if (!rooms_[p.room].npcs.contains(npc))
        {
            reply(p, "ERR 404 NPC_NOT_FOUND");
            return;
        }

        // Check whether this NPC has any dialogue.
        if (npcDialogue_[npc].isEmpty())
        {
            reply(p, "OK no response");
            return;
        }

        // Get the first dialogue line for this NPC.
        //
        // first() returns the first element in the dialogue list.
        //
        // Build a JSON object containing:
        // - the NPC ID;
        // - the dialogue text.
        //
        // Convert it into compact JSON and send it to the player.
        reply(
            p,
            "OK " + QString::fromUtf8(
                QJsonDocument(
                    QJsonObject{
                        {"npc", npc},
                        {"dialogue", npcDialogue_[npc].first()}
                    }
                ).toJson(QJsonDocument::Compact)
            )
        );

        return;
    }


    // -------------------------------------------------
    // ATTACK COMMAND

    if (cmd == "ATTACK")
    {
        // Convert the target NPC ID to lowercase.
        QString npc = arg.toLower();

        // Check that the target:
        // 1. Is present in the player's current room.
        // 2. Has an entry in enemyHp_, meaning it is an enemy.

        if (!rooms_[p.room].npcs.contains(npc))
        {
            sendError(p, 404, "NPC_NOT_FOUND");
            return;
        }

        if (!enemyHp_.contains(npc))
        {
            sendError(p, 405, "NPC_NOT_HOSTILE");
            return;
        }
        // Calculate the player's attack damage.
        //
        // The ternary operator has this structure:
        // condition ? value_if_true : value_if_false
        //
        // If the player is defending, damage is 0.
        // Otherwise, damage is 10.
        int damage = p.defending ? 0 : 10;

        // Subtract the damage from the enemy's health.
        enemyHp_[npc] -= damage;

        // Create a description of the attack.
        QString result =
            p.name + " hits " + npc + " for " +
            QString::number(damage) + " damage.";


        // ----------------------------------------------
        // CHECK WHETHER THE ENEMY HAS BEEN DEFEATED

        if (enemyHp_[npc] <= 0)
        {
            // Remove the defeated enemy from the room.
            rooms_[p.room].npcs.removeOne(npc);

            // Remove the enemy's health information.
            enemyHp_.remove(npc);

            // Add a defeat message to the combat result.
            result += " Enemy defeated!";

            // Record the player's quest progress.
            //
            // insert() adds the completed objective
            // to this player's quest progress set.
            questProgress_[p.name].insert("defeated_beast");
        }
        else
        {
            // The enemy is still alive and counterattacks.
            //
            // If the player was defending, the counterattack
            // deals 2 damage.
            //
            // Otherwise, it deals 8 damage.
            int counter = p.defending ? 2 : 8;

            // Reduce the player's health.
            p.hp -= counter;

            // Add the counterattack information to the result.
            result +=
                " The enemy counters for " +
                QString::number(counter) + ".";
        }


        // -------------------------------------------
        // FINISH THE COMBAT ACTION

        // Reset the defending state.
        // Defending only affects this attack calculation.
        p.defending = false;

        // Send the combat result to the player.
        reply(p, "OK " + result);

        // Broadcast the combat result to players in the room.
        broadcastRoom(p.room, "EVT ROOM COMBAT " + result);

        // Record the combat event in the server log.
        log(
            "INFO",
            "combat",
            {
                {"player", p.name},
                {"enemy", npc},
                {"result", result}
            }
        );


        // ----------------------------------------------------
        // CHECK WHETHER THE PLAYER HAS BEEN DEFEATED

        // If the player's health reaches zero or below,
        // restore their health and send them back to the square.
        if (p.hp <= 0)
        {
            // Restore the player's health to 50.
            p.hp = 50;

            // Move the player to the starting room.
            p.room = "square";

            // Notify the player about the respawn.
            reply(p, "EVT COMBAT RESPAWN hp=50 room=square");
        }

        return;
    }


    // DEFEND COMMAND

    if (cmd == "DEFEND")
    {
        // Set the player's defending flag to true.
        //
        // ATTACK checks this value when calculating damage
        // and the enemy's counterattack.
        p.defending = true;

        // Confirm that the player is defending.
        reply(p, "OK defending");

        return;
    }


    // ----------------------
    // FLEE COMMAND

    if (cmd == "FLEE")
    {
        // Move the player directly back to the starting room.
        p.room = "square";

        // Reset the defending state.
        p.defending = false;

        // Confirm that the player has fled.
        reply(p, "OK fled room=square");

        // Display the starting room's information.
        showLook(p);

        return;
    }


    // --------------------------------------------------------
    // STATUS COMMAND

    if (cmd == "STATUS")
    {
        // Create a JSON object containing the player's status.
        //
        // hp     = current health points.
        // room   = current room ID.
        // combat = whether the player is defending or ready.
        //
        // The ternary operator chooses the correct status text.
        reply(
            p,
            "OK " + QString::fromUtf8(
                QJsonDocument(
                    QJsonObject{
                        {"hp", p.hp},
                        {"room", p.room},
                        {
                            "combat",
                            p.defending ? "defending" : "ready"
                        }
                    }
                ).toJson(QJsonDocument::Compact)
            )
        );

        return;
    }


    // --------------------------------------------------------
    // QUESTS COMMAND
    // --------------------------------------------------------

    if (cmd == "QUESTS")
    {
        // Return a description of the available quests.
        //
        // This command only lists the quests.
        // It does not check or update quest progress.
        reply(
            p,
            "OK quests: quest.herbs (bring herbs), "
            "quest.beast (defeat cave_beast)"
        );

        return;
    }


    // ------------------------------------=----------------
    // QUEST COMMAND

    if (cmd == "QUEST")
    {
        // Check whether the player requested the herbs quest.
        if (arg == "herbs")
        {
            // The herbs quest can be completed
            // if the player has herbs in their inventory.
            if (p.inventory.contains("herbs"))
            {
                // Remove the herbs from the player's inventory.
                p.inventory.removeOne("herbs");

                // Record that the herbs quest has been completed.
                questProgress_[p.name].insert("herbs_done");

                // Send the completion message and reward information.
                reply(
                    p,
                    "OK quest.herbs completed; reward=20hp"
                );

                // Increase the player's health by 20.
                //
                // qMin() returns the smaller of two values.
                // This prevents health from exceeding 100.
                p.hp = qMin(100, p.hp + 20);
            }
            else
            {
                // The player does not have the required herbs.
                // Tell them where to find them.
                reply(
                    p,
                    "OK quest.herbs active; find Healing Herbs in the forest"
                );
            }
        }

        // Check whether the player requested the beast quest.
        else if (arg == "beast")
        {
            // Check whether the player has defeated the cave beast.
            //
            // contains() checks whether the completed objective
            // exists in this player's quest progress set.
            //
            // If it exists, the quest is completed.
            // Otherwise, it is still active.
            reply(
                p,
                questProgress_[p.name].contains("defeated_beast")
                    ? "OK quest.beast completed"
                    : "OK quest.beast active; defeat cave_beast"
            );
        }

        // The argument does not match a known quest.
        else
        {
            reply(p, "ERR 404 unknown quest");
        }

        // Record which quest the player checked.
        log(
            "INFO",
            "quest",
            {{"player", p.name}, {"quest", arg}}
        );

        return;
    }


    // -----------------------------------------------------------
    // WHO COMMAND

    if (cmd == "WHO")
    {
        // Create two JSON arrays:
        //
        // roomPlayers = players in the current room.
        // all         = all registered players on the server.
        QJsonArray roomPlayers;
        QJsonArray all;

        // Iterate through all registered players.
        for (const Player &other : players_)
        {
            // Add each player's name to the server-wide list.
            all.append(other.name);

            // If this player is in the same room as the requester,
            // also add their name to the room-specific list.
            if (other.room == p.room)
            {
                roomPlayers.append(other.name);
            }
        }

        // Build the response.
        //
        // "room" contains the names of players in this room.
        // "server" contains the total number of registered players.
        reply(
            p,
            "OK " + QString::fromUtf8(
                QJsonDocument(
                    QJsonObject{
                        {"room", roomPlayers},
                        {"server", all.size()}
                    }
                ).toJson(QJsonDocument::Compact)
            )
        );

        return;
    }


    // ------------------------------------------------------
    // GROUP COMMAND

    if (cmd == "GROUP")
    {
        QString action = arg.section(' ', 0, 0).toUpper();
        QString target = arg.section(' ', 1).trimmed();

        // --------------------------------------------------
        // GROUP CREATE

        if (action == "CREATE")
        {
            if (!p.groupId.isEmpty())
            {
                sendError(p, 402, "ALREADY_IN_GROUP");
                return;
            }

            Group group;

            // Generate a unique group ID.
            group.id = QUuid::createUuid().toString(QUuid::WithoutBraces);

            // The player who creates the group becomes its leader.
            group.leader = p.name;
            group.members.insert(p.name);

            // Save the group and link the player to it.
            groups_.insert(group.id, group);
            p.groupId = group.id;

            reply(p, "OK group=" + group.id);

            log(
                "INFO",
                "group_created",
                {
                    {"group", group.id},
                    {"leader", p.name}
                }
            );

            return;
        }

        // --------------------------------------------------
        // GROUP INVITE

        if (action == "INVITE")
        {
            if (p.groupId.isEmpty())
            {
                sendError(p, 401, "NOT_IN_GROUP");
                return;
            }

            if (target.isEmpty())
            {
                sendError(p, 400, "USERNAME_REQUIRED");
                return;
            }

            auto groupIt = groups_.find(p.groupId);

            if (groupIt == groups_.end())
            {
                p.groupId.clear();
                sendError(p, 401, "NOT_IN_GROUP");
                return;
            }

            // Find the requested player.
            QTcpSocket *targetSocket = nullptr;
            QString targetName;

            for (auto it = players_.begin(); it != players_.end(); ++it)
            {
                if (it->name.compare(target, Qt::CaseInsensitive) == 0)
                {
                    targetSocket = it.key();
                    targetName = it->name;
                    break;
                }
            }

            if (!targetSocket)
            {
                sendError(p, 404, "PLAYER_NOT_FOUND");
                return;
            }

            if (!players_[targetSocket].groupId.isEmpty())
            {
                sendError(p, 402, "ALREADY_IN_GROUP");
                return;
            }

            // Store the invitation using the player's actual username.
            groupIt->invited.insert(targetName);

            // Send the invitation event directly to that player.
            send(
                targetSocket,
                "EVT GROUP INVITE " + groupIt->leader
            );

            reply(p, "OK");

            log(
                "INFO",
                "group_invite",
                {
                    {"group", groupIt->id},
                    {"from", p.name},
                    {"to", targetName}
                }
            );

            return;
        }

        // --------------------------------------------------
        // GROUP JOIN

        if (action == "JOIN")
        {
            if (!p.groupId.isEmpty())
            {
                sendError(p, 402, "ALREADY_IN_GROUP");
                return;
            }

            if (target.isEmpty())
            {
                sendError(p, 400, "LEADER_NAME_REQUIRED");
                return;
            }

            // Find the group using its leader's username.
            auto groupIt = groups_.begin();

            while (groupIt != groups_.end() &&
                groupIt->leader.compare(
                    target,
                    Qt::CaseInsensitive
                ) != 0)
            {
                ++groupIt;
            }

            if (groupIt == groups_.end())
            {
                sendError(p, 404, "GROUP_NOT_FOUND");
                return;
            }

            // Only invited players can join.
            if (!groupIt->invited.contains(p.name))
            {
                sendError(p, 403, "INVITATION_REQUIRED");
                return;
            }

            QString groupId = groupIt->id;

            groupIt->invited.remove(p.name);
            groupIt->members.insert(p.name);

            p.groupId = groupId;

            // Notify all group members, including the new member.
            broadcastGroup(
                groupId,
                "EVT GROUP JOIN " + p.name
            );

            reply(p, "OK group=" + groupId);

            log(
                "INFO",
                "group_join",
                {
                    {"group", groupId},
                    {"player", p.name}
                }
            );

            return;
        }

        // --------------------------------------------------
        // GROUP LEAVE

        if (action == "LEAVE")
        {
            if (p.groupId.isEmpty())
            {
                sendError(p, 401, "NOT_IN_GROUP");
                return;
            }

            QString groupId = p.groupId;

            auto groupIt = groups_.find(groupId);

            if (groupIt == groups_.end())
            {
                p.groupId.clear();
                sendError(p, 401, "NOT_IN_GROUP");
                return;
            }

            // Notify the group that this player is leaving.
            broadcastGroup(
                groupId,
                "EVT GROUP LEAVE " + p.name
            );

            groupIt->members.remove(p.name);
            p.groupId.clear();

            // If the leader leaves, dissolve the group.
            if (groupIt->leader == p.name)
            {
                for (const QString &memberName : groupIt->members)
                {
                    for (auto it = players_.begin(); it != players_.end(); ++it)
                    {
                        if (it->name == memberName)
                        {
                            it->groupId.clear();
                            break;
                        }
                    }
                }

                groups_.erase(groupIt);
            }
            else if (groupIt->members.isEmpty())
            {
                groups_.erase(groupIt);
            }

            reply(p, "OK");

            log(
                "INFO",
                "group_leave",
                {
                    {"group", groupId},
                    {"player", p.name}
                }
            );

            return;
        }

        // --------------------------------------------------
        // INVALID GROUP ACTION

        sendError(p, 400, "UNKNOWN_GROUP_COMMAND");
        return;
    }


    // -------------------------------------------------------
    // QUIT COMMAND

    if (cmd == "QUIT")
    {
        // Send a goodbye message to the player.
        reply(p, "OK bye");

        // Start disconnecting the TCP socket from the server.
        //
        // The disconnected signal will trigger the cleanup
        // callback connected in acceptConnections().
        p.socket->disconnectFromHost();

        return;
    }


    // ------------------------------------------------------
    // UNKNOWN COMMAND

    // If none of the conditions above matched,
    // the server does not recognise the command.
    reply(p, "ERR 400 unknown command");
}


// ======================================
// REMOVE A DISCONNECTED PLAYER

// This function cleans up a player's game state
// when their TCP socket disconnects.
void GameServer::removePlayer(QTcpSocket *socket)
{
    // Check whether this socket belongs to a registered player.
    //
    // If it does not, there is nothing to remove.
    if (!players_.contains(socket))
    {
        return;
    }

    // Save the player's name and room BEFORE removing the player.
    //
    // We need these values later to notify other players.

    QString name = players_[socket].name;
    QString room = players_[socket].room;
    QString groupId = players_[socket].groupId;

    // Clean up group membership before removing the player.
    if (!groupId.isEmpty() && groups_.contains(groupId))
    {
        auto groupIt = groups_.find(groupId);

        // Notify the group that this player has left.
        broadcastGroup(
            groupId,
            "EVT GROUP LEAVE " + name
        );

        groupIt->members.remove(name);

        // If the leader disconnects, dissolve the group.
        if (groupIt->leader == name)
        {
            for (const QString &memberName : groupIt->members)
            {
                for (auto it = players_.begin(); it != players_.end(); ++it)
                {
                    if (it->name == memberName)
                    {
                        it->groupId.clear();
                        break;
                    }
                }
            }

            groups_.erase(groupIt);
        }
        else if (groupIt->members.isEmpty())
        {
            groups_.erase(groupIt);
        }
    }

    // Remove the player from the players_ container.
    players_.remove(socket);

    // Notify the remaining players in the room
    // that this player has left.
    broadcastRoom(
        room,
        "EVT ROOM PRESENCE LEAVE " + name
    );

    // Notify all remaining connected players
    // that this player has disconnected.
    broadcastGlobal(
        "EVT GLOBAL PRESENCE LEAVE " + name
    );

    // Record the disconnection in the server log.
    log(
        "INFO",
        "disconnect",
        {
            {"player", name},
            {"ip", socket->peerAddress().toString()}
        }
    );
}