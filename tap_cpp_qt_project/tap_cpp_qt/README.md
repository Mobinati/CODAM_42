*This project has been created as part of the 42 curriculum by \<mtousian\>, \<ecarabal\>.*

# TAP — The Answer Protocol

## Description

TAP is a small multiplayer, shared-world retro text adventure game.

The project uses a TCP server to manage the game world and connected players. Players can interact with the world using either a command-line client (CLI) or a graphical client (GUI) built with Qt.

Both clients connect to the same server, allowing multiple players to explore the world and interact with each other.

## Requirements

Before building the project, make sure you have:

- Linux (Ubuntu recommended)
- C++17 compatible compiler
- CMake 3.16 or newer
- Qt 6 (Core, Network and Widgets)
- Make

### Installing dependencies (Ubuntu)

Open a terminal and run:

```bash
sudo apt update
sudo apt install build-essential cmake qt6-base-dev qt6-base-dev-tools
```

This installs the C++ compiler, CMake, Make and the Qt 6 development packages required by the project.

## Building the Project

Clone the repository and enter the project directory:

```bash
git clone <repository-url>
cd tap_cpp_qt_project/tap_cpp_qt
```

Configure the project:

```bash
cmake -S . -B build
```

Compile all three applications:

```bash
cmake --build build
```

After a successful build, the `build/` directory should contain:

```text
build/
├── tap-server
├── tap-cli
└── tap-gui
```

You are now ready to run the game!

## Running the Game

**Important:** The server must be running before connecting either client.

### 1. Start the server

Open a terminal inside the project directory and run:

```bash
./build/tap-server
```

The server will start listening for incoming TCP connections on port `4242`.

Keep this terminal open while playing.

### 2. Connect using the command-line client (CLI)

Open a second terminal and run:

```bash
./build/tap-cli 127.0.0.1 4242
```

The arguments are:

- `127.0.0.1`: the server address (localhost).
- `4242`: the server port.

Both arguments are optional. If omitted, the CLI uses localhost and port 4242 by default.

You can now enter your player name and start playing.

### 3. Connect using the graphical client (GUI)

Open another terminal and run:

```bash
./build/tap-gui
```

The GUI connects automatically to localhost on port `4242`.

You can use the graphical interface to interact with the same game world as the CLI players.

### 4. Test multiplayer

You can connect multiple clients to the same server.

For example:

- Terminal 1: Server
- Terminal 2: CLI player 1
- Terminal 3: CLI player 2
- Terminal 4: GUI player

Each player shares the same world and can interact with other connected players.

## Architecture

The project contains three main applications:

- **tap-server:** Manages the game world, players, commands, combat, quests and communication.
- **tap-cli:** Provides a terminal-based interface for connecting and interacting with the server.
- **tap-gui:** Provides a graphical interface using Qt Widgets.

The server uses `QTcpServer` and `QTcpSocket` within Qt's event loop. Each connected socket is associated with a player record.

Incoming commands are read by `handleLine()` and processed by `handleCommand()`.

The event-driven architecture allows the server to handle multiple players without blocking while waiting for one player.

Both clients use asynchronous socket reads, allowing incoming server messages to be received while players interact with the game.

## Protocol Implementation

**Important:** The supplied subject includes sample protocol lines but does not provide the complete RFC 42TAP specification, ABNF, exact error table or all event schemas.

This implementation therefore uses UTF-8, one command per newline and plain-text replies and events inspired by the subject examples. It should not be considered certified RFC 42TAP compliant.

Implemented commands:

`CONNECT`, `LOOK`, `MOVE`, `CHAT GLOBAL`, `CHAT ROOM`, `TAKE`, `DROP`, `INVENTORY`, `TALK`, `ATTACK`, `STATUS`, `QUEST`, `QUESTS`, `WHO`, `GROUP`, `QUIT`.

Additional commands:

`DEFEND` and `FLEE`.

Group chat is currently a documented placeholder. Some event names and error codes are provisional.

When the complete RFC becomes available, parsing and output should be updated in `GameServer::handleLine()`, `handleCommand()` and the reply helpers.

## Combat System

Players start with 100 HP.

- A normal attack deals 10 damage.
- The enemy counterattacks for 8 damage.
- DEFEND reduces the next counterattack to 2 damage. In this teaching implementation, the player's next attack is also treated as a guarded action.
- FLEE returns the player to the village square.
- When a player's HP reaches zero, they respawn at the square with 50 HP.

These are game design choices and are not RFC requirements.

## Quest System

There are two available quests:

- **QUEST herbs:** Find and deliver Healing Herbs. Delivering the item consumes it and restores up to 20 HP.
- **QUEST beast:** Complete the quest by defeating the cave beast.

Quest progress is stored in server memory and resets when the server restarts.

## World Design

The sample world contains nine rooms:

- Square
- Inn
- Market
- Forest
- Bridge
- Cave
- Tower
- Harbour
- Garden

The first eight rooms form a connected loop, while the garden is an optional branch.

There are three NPCs:

- `guide`: Provides dialogue.
- `merchant`: Provides dialogue.
- `cave_beast`: An enemy that players can fight.

Four item instances are placed throughout the world.

The sample world is currently created directly inside `loadWorld()`. The `data/world.json` file is a reference inventory of the sample content and is not yet used as a general-purpose world loader.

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
MOVE north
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
- Talking to NPCs.
- Fighting `cave_beast` in the cave.
- Sending global and room messages between players.
- Connecting through the CLI and GUI at the same time.

This is a manual starter test plan. Automated integration tests should be added.

## Makefile Commands

If you prefer using the provided Makefile, the following commands are available:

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