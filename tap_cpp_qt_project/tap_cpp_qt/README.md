*This project has been created as part of the 42 curriculum by <login1>, <login2>.*

# TAP — The Answer Protocol

## Description
TAP is a small shared-world retro text adventure. A TCP server manages a shared game world. Players can connect using either the command-line client or the Qt graphical client.

## Instructions
Requirements: C++17, CMake 3.16+, Qt 6 (Core, Network, Widgets), and a C++ compiler.

```sh
make install
make run-server
```
In another terminal:
```sh
./build/tap-cli 127.0.0.1 4242
```
Or launch the GUI:
```sh
./build/tap-gui
```
The GUI connects to localhost port 4242. The CLI accepts optional host and port arguments.

## Architecture
The server uses `QTcpServer` and `QTcpSocket` in Qt's event loop. Each socket has a small player record. Commands are parsed by `handleLine` and dispatched by `handleCommand`. The event-loop model avoids blocking the server while waiting for one player. Both clients use asynchronous socket reads, so incoming events can appear while a player is composing a command.

## Protocol Implementation
**Important assumption:** the supplied subject includes sample lines but not the complete RFC 42TAP text, ABNF, exact error table, or all event schemas. This starter therefore uses UTF-8, one command per newline, and plain-text replies/events inspired by the subject examples. It is not certified RFC 42TAP compliant.

Implemented commands: CONNECT, LOOK, MOVE, CHAT GLOBAL/ROOM, TAKE, DROP, INVENTORY, TALK, ATTACK, STATUS, QUEST, QUESTS, WHO, GROUP, QUIT. Additional commands: DEFEND and FLEE. Group chat is currently a documented placeholder. Some event names and error codes are provisional. When the RFC is available, update parsing and output in `GameServer::handleLine`, `handleCommand`, and the reply helpers.

## Combat System
Players begin with 100 HP. A normal attack deals 10 damage and the enemy counterattacks for 8. DEFEND reduces the next counterattack to 2 and the player's next attack is treated as a guarded action in this simple teaching implementation. FLEE returns the player to the village square. At zero HP, a player respawns at the square with 50 HP. These are design choices, not RFC requirements.

## Quest System
`QUEST herbs` asks the player to find and deliver Healing Herbs. Delivery consumes the item and restores up to 20 HP. `QUEST beast` completes after the cave beast is defeated. Progress is held in server memory and resets when the server restarts.

## World Design
The sample map has nine rooms: square, inn, market, forest, bridge, cave, tower, harbour and garden. The first eight form a connected loop; garden is an optional branch. NPC roles are guide (dialogue), merchant (dialogue) and cave_beast (enemy). Four item instances are placed in rooms. The sample server currently builds this small world in `loadWorld()`; `data/world.json` is a reference inventory of the sample content, not yet a general-purpose world loader.

## Server Logging
The server writes one JSON object per line to `tap-server.jsonl` and also prints records to standard output. It records timestamps, connection IPs, commands, responses, item changes, combat, quests and disconnects. INFO is used for normal events. Flood detection and dedicated WARN/ERROR classification are not yet implemented and should be added before claiming full compliance with the logging checklist.

## Group Contributions
Replace this section with the real names/logins and actual work of each team member. Suggested split:
- Member 1: server, command handling, TCP tests.
- Member 2: CLI client and protocol testing.
- Member 3: GUI client and world design.
Do not claim work that a member did not perform.

## Building and Running
- `make install`: configure and compile all three executables.
- `make run-server`: build and run the server.
- `make run-client`: build and run CLI client.
- `make run-client-gui`: build and run GUI client.
- `make lint`: run clang-format checks if clang-format is installed.
- `make clean`: remove generated build files.

## Testing
Start one server, then connect two clients. In each client run CONNECT with a different name, LOOK, MOVE north, CHAT ROOM hello, INVENTORY, TAKE herbs when in the forest, DROP herbs, STATUS, WHO, QUEST herbs, and QUIT. Test the same actions from CLI and GUI to check that clients are interchangeable. Test invalid movement and taking an absent item to see error responses. Test ATTACK cave_beast from the cave. This is a manual starter test plan; automated integration tests should be added.

## Resources
- Qt TCP server documentation: https://doc.qt.io/qt-6/qtcpserver.html
- Qt TCP socket documentation: https://doc.qt.io/qt-6/qtcpsocket.html
- Qt network programming overview: https://doc.qt.io/qt-6/qtnetwork-programming.html
- Qt CMake getting started: https://doc.qt.io/qt-6/cmake-get-started.html

AI was used to draft a beginner-oriented starter structure, explanatory comments, and documentation. All code must be reviewed, compiled, tested, and understood by the group. The RFC was not available during generation, so protocol details marked as assumptions must be checked against the official document.
