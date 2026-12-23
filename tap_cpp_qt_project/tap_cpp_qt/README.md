*This project has been created as part of the 42 curriculum by <ecarabal>, <mtousian>.*

# TAP — The Answer Protocol

## Description

TAP is a small multiplayer, shared-world retro text adventure game.

A TCP server manages the game world and connected players. Players can explore the world and interact with it using either a command-line client (CLI) or a graphical client (GUI) built with Qt. Both clients connect to the same server, so CLI and GUI players share the same world.

## Game Preview

### World map

The map below shows the rooms and the directions in which players can travel. The arrows represent exits implemented by the game.

```mermaid
flowchart TB
    SQ["VILLAGE SQUARE\nSTART"]
    INN["OLD INN"]
    M["MARKET"]
    F["WHISPERING FOREST"]
    G["HIDDEN GARDEN"]
    B["OLD BRIDGE"]
    C["ECHO CAVE"]
    T["WATCH TOWER"]
    H["QUIET HARBOUR"]

    SQ -->|North| INN
    INN -->|South| SQ
    SQ -->|East| M
    M -->|West| SQ
    M -->|North| F
    F -->|South| M
    F -->|East| B
    B -->|West| F
    F -->|North| G
    G -->|South| F
    B -->|South| C
    C -->|North| B
    C -->|East| T
    T -->|West| C
    T -->|South| H
    H -->|West| SQ
```

This diagram is rendered directly by GitHub, so it does not depend on an image file.

### The locations

Each location has its own image. The pictures are visual illustrations of the game locations; the actual room descriptions and available exits are provided by the server when a player uses `LOOK`.

| Location | Image | What to expect |
|---|---|---|
| Village Square | ![Village Square](images/SQUARE.JPG) | Starting location. The guide is here. |
| Old Inn | ![Old Inn](images/INN.JPG) | Connected to the Village Square by the north/south exits. |
| Market | ![Market](images/MARKET.JPG) | The merchant and bread can be found here. |
| Whispering Forest | ![Forest](images/FOREST.JPG) | Healing Herbs can be found here. |
| Old Bridge | ![Bridge](images/BRIDGE.JPG) | Connects the forest and the cave. |
| Echo Cave | ![Cave](images/CAVE.JPG) | The cave beast and the old key are here. |
| Watch Tower | ![Tower](images/TOWER.JPG) | Connected to the cave and the harbour. |
| Quiet Harbour | ![Harbour](images/HARBOUR.JPG) | Has an exit back to the Village Square. |
| Hidden Garden | ![Garden](images/GARDEN.JPG) | An optional branch north of the forest; the crystal is here. |

## Game World and Map Connections

The game contains nine rooms. The Village Square is the starting room. The garden is an optional branch from the forest.

| From | Direction | Destination |
|---|---|---|
| Village Square | North | Old Inn |
| Village Square | East | Market |
| Old Inn | South | Village Square |
| Market | West | Village Square |
| Market | North | Whispering Forest |
| Whispering Forest | South | Market |
| Whispering Forest | East | Old Bridge |
| Whispering Forest | North | Hidden Garden |
| Old Bridge | West | Whispering Forest |
| Old Bridge | South | Echo Cave |
| Echo Cave | North | Old Bridge |
| Echo Cave | East | Watch Tower |
| Watch Tower | West | Echo Cave |
| Watch Tower | South | Quiet Harbour |
| Quiet Harbour | West | Village Square |
| Hidden Garden | South | Whispering Forest |

Movement is directional: a connection in one direction does not automatically mean that the reverse exit is available. Use `LOOK` to see the exits from your current room.

## How to Play

### 1. Connect

Before registration, the server expects a `CONNECT` command:

```text
CONNECT player_name
```

Choose a name that is not already in use. Names cannot contain spaces and must be no longer than 20 characters.

### 2. Explore

Use:

```text
LOOK
MOVE north
MOVE south
MOVE east
MOVE west
```

- `LOOK` displays your current room, its description, exits, items, NPCs and other players in the room.
- `MOVE direction` moves you through an available exit.
- If there is no exit in that direction, the server returns an error.

### 3. Collect and manage items

The world contains four item instances:

| Item | Location | Purpose |
|---|---|---|
| `herbs` | Whispering Forest | Used to complete the herbs quest and restore health. |
| `bread` | Market | Can be collected and carried. |
| `old_key` | Echo Cave | Can be collected and carried. |
| `crystal` | Hidden Garden | Can be collected and carried. |

Commands:

```text
TAKE herbs
INVENTORY
DROP herbs
```

You can take an item only when it is in your current room. You can drop an item only when it is in your inventory. Items dropped in a room become available there.

### 4. Talk to characters

There are three NPCs (non-player characters):

- `guide` — found in the Village Square.
- `merchant` — found in the Market.
- `cave_beast` — an enemy in the Echo Cave.

Use `TALK npc_name` when you are in the same room as a character. The guide and merchant provide dialogue. The cave beast is the combat enemy.

### 5. Fight and defend

The combat system uses hit points (HP):

- Players start with 100 HP.
- A normal player attack deals 10 damage.
- The cave beast counterattacks for 8 damage after a normal attack if it survives.
- `DEFEND` prepares a guarded action. In this implementation, the next attack deals no damage to the enemy and reduces its counterattack to 2 damage.
- `FLEE` sends the player back to the Village Square.
- If a player's HP reaches zero, the player respawns in the Village Square with 50 HP.

Useful commands:

```text
STATUS
ATTACK cave_beast
DEFEND
FLEE
```

These combat values and behaviours are game implementation choices, not requirements of the TAP protocol.

### 6. Complete quests

There are two quests:

**Herbs quest**

1. Go to the Whispering Forest.
2. Take the `herbs` item.
3. Use `QUEST herbs` to deliver the herbs.
4. The item is consumed and your health is restored by up to 20 HP (maximum 100 HP).

**Beast quest**

1. Travel through the Old Bridge to the Echo Cave.
2. Defeat `cave_beast`.
3. Use `QUEST beast` to check the quest.

Use `QUESTS` to list the available quests. Quest progress is stored in server memory and resets when the server restarts.

### 7. Interact with other players

All connected players share the same world.

```text
CHAT ROOM Hello everyone in this room!
CHAT GLOBAL Hello everyone online!
WHO
```

- `CHAT ROOM message` sends a message to players in your current room.
- `CHAT GLOBAL message` sends a message to all connected players.
- `WHO` shows the players in your current room and the server's connected-player count.
- `GROUP` is currently a placeholder; use room chat instead.
- `QUIT` disconnects the client.

## Command Reference

| Command | Description |
|---|---|
| `CONNECT name` | Register a player name. |
| `LOOK` | Show the current room, exits, items, NPCs and players. |
| `MOVE direction` | Move through an available exit. |
| `TAKE item` | Pick up an item in the current room. |
| `DROP item` | Drop an item from your inventory. |
| `INVENTORY` | Show carried items. |
| `TALK npc` | Talk to an NPC in the current room. |
| `ATTACK enemy` | Attack an enemy in the current room. |
| `DEFEND` | Prepare a guarded action for the next attack. |
| `FLEE` | Return to the Village Square. |
| `STATUS` | Show player HP, room and combat status. |
| `QUESTS` | List available quests. |
| `QUEST name` | Check or complete a quest. |
| `WHO` | Show players in the current room and connected-player count. |
| `CHAT ROOM message` | Send a message to the current room. |
| `CHAT GLOBAL message` | Send a message to all connected players. |
| `GROUP` | Placeholder; group feature is not configured. |
| `QUIT` | Disconnect from the server. |

## Requirements

Before building the project, make sure you have:

- Linux (Ubuntu recommended)
- C++17 compatible compiler
- CMake 3.16 or newer
- Qt 6 (Core, Network and Widgets)
- Make

### Installing dependencies (Ubuntu)

```bash
sudo apt update
sudo apt install build-essential cmake qt6-base-dev qt6-base-dev-tools
```

## Building the Project

Clone the repository and enter the project directory:

```bash
git clone <repository-url>
cd tap_cpp_qt_project/tap_cpp_qt
```

Configure and compile:

```bash
cmake -S . -B build
cmake --build build
```

After a successful build, the `build/` directory should contain:

```text
build/
├── tap-server
├── tap-cli
└── tap-gui
```

## Running the Game

**The server must be running before either client can connect.**

### 1. Start the server

In the project directory, run:

```bash
./build/tap-server
```

The server listens for incoming TCP connections on port `4242`. Keep this terminal open.

### 2. Start the CLI client

Open a second terminal:

```bash
./build/tap-cli 127.0.0.1 4242
```

- `127.0.0.1` is the server address (localhost).
- `4242` is the server port.

Both arguments are optional. If omitted, the CLI uses localhost and port 4242 by default.

### 3. Start the GUI client

Open another terminal and run:

```bash
./build/tap-gui
```

The GUI connects automatically to localhost on port `4242`.

### 4. Test multiplayer

You can connect multiple clients to the same server:

- Terminal 1: Server
- Terminal 2: CLI player 1
- Terminal 3: CLI player 2
- Terminal 4: GUI player

Each client connects to the same server and shares the same game world.

## Architecture

The project contains three main applications:

- **tap-server:** Manages the game world, players, commands, combat, quests and communication.
- **tap-cli:** Provides a terminal-based interface for connecting and interacting with the server.
- **tap-gui:** Provides a graphical interface using Qt Widgets.

The server uses `QTcpServer` and `QTcpSocket` within Qt's event loop. Each connected socket is associated with a player record.

Incoming commands are read by `handleLine()` and processed by `handleCommand()`. The event-driven architecture allows the server to handle multiple players without blocking while waiting for one player.

Both clients use asynchronous socket reads, allowing incoming server messages to be received while players interact with the game.

## Protocol Implementation

**Important:** The supplied subject includes sample protocol lines but does not provide the complete RFC 42TAP specification, ABNF, exact error table or all event schemas.

This implementation uses UTF-8, one command per newline and plain-text replies and events inspired by the subject examples. It should not be considered certified RFC 42TAP compliant.

Implemented commands include:

`CONNECT`, `LOOK`, `MOVE`, `CHAT GLOBAL`, `CHAT ROOM`, `TAKE`, `DROP`, `INVENTORY`, `TALK`, `ATTACK`, `STATUS`, `QUEST`, `QUESTS`, `WHO`, `GROUP` and `QUIT`.

Additional commands are `DEFEND` and `FLEE`.

Group chat is currently a documented placeholder. Some event names and error codes are provisional. When the complete RFC becomes available, parsing and output should be checked against it, especially in `GameServer::handleLine()`, `handleCommand()` and the reply helpers.

## Server Logging

The server records events in `tap-server.jsonl`, using one JSON object per line. It also prints log records to the terminal.

Logged information includes:

- Timestamps
- Connection IP addresses
- Commands and responses
- Item changes
- Combat events
- Quest progress
- Player disconnections

INFO is used for normal events. Flood detection and dedicated WARN/ERROR classification are not yet implemented.

## Testing

To test the project manually:

1. Start the server.
2. Connect at least two clients using the CLI or GUI.
3. Register each player with a different name using `CONNECT`.
4. Try the following commands:

```text
LOOK
MOVE east
CHAT ROOM hello
INVENTORY
TAKE herbs
DROP herbs
STATUS
WHO
QUEST herbs
QUIT
```

You can also test:

- Invalid movement directions.
- Taking an item that is not in the current room.
- Talking to an NPC in a different room.
- Fighting `cave_beast` in the cave.
- Sending global and room messages between players.
- Connecting through the CLI and GUI at the same time.
- Taking an item, dropping it, and checking that it appears in the room.

This is a manual starter test plan. Automated integration tests should be added.

## Project Structure

```text
tap_cpp_qt/
├── images/
│   ├── GAME_MAP.JPG
│   ├── SQUARE.JPG
│   ├── INN.JPG
│   ├── MARKET.JPG
│   ├── FOREST.JPG
│   ├── BRIDGE.JPG
│   ├── CAVE.JPG
│   ├── TOWER.JPG
│   ├── HARBOUR.JPG
│   └── GARDEN.JPG
├── data/
├── src/
├── tests/
├── CMakeLists.txt
├── Makefile
└── README.md
```

The image links in this README are relative to the project root. Keep the filenames and capitalization exactly as shown because GitHub paths are case-sensitive.

## Makefile Commands

| Command | Description |
|---|---|
| `make install` | Configure and compile all applications. |
| `make run-server` | Build and start the server. |
| `make run-client` | Build and start the CLI client. |
| `make run-client-gui` | Build and start the GUI client. |
| `make lint` | Run clang-format checks, if installed. |
| `make clean` | Remove generated build files. |

## Resources

- [Qt TCP Server Documentation](https://doc.qt.io/qt-6/qtcpserver.html)
- [Qt TCP Socket Documentation](https://doc.qt.io/qt-6/qtcpsocket.html)
- [Qt Network Programming](https://doc.qt.io/qt-6/qtnetwork-programming.html)
- [Qt CMake Getting Started](https://doc.qt.io/qt-6/cmake-get-started.html)

## Acknowledgements

AI tools were used to help draft beginner-oriented documentation, explanatory comments and parts of the starter structure. All code should be reviewed, compiled, tested and understood by the project team.

The complete RFC specification was not available during development. Protocol assumptions and provisional implementations should therefore be checked against the official document.
