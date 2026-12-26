#include "main_window.h"

#include <QSizePolicy>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGroupBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QPixmap>
#include <QDateTime>
#include <QDialog>
#include <QHash>
#include <QStringList>
#include <QMessageBox>
#include <QSplitter>
#include <QFrame>

namespace
{
QString panelStyle()
{
    return QStringLiteral(
        "QGroupBox {"
        "  background: #202b38;"
        "  border: 1px solid #405064;"
        "  border-radius: 9px;"
        "  margin-top: 12px;"
        "  padding: 10px;"
        "  color: #f0eee8;"
        "  font-weight: 600;"
        "}"
        "QGroupBox::title {"
        "  subcontrol-origin: margin;"
        "  left: 12px;"
        "  padding: 0 5px;"
        "}"
    );
}

QString buttonStyle()
{
    return QStringLiteral(
        "QPushButton {"
        "  background: #b95e3e;"
        "  color: #ffffff;"
        "  border: 0;"
        "  border-radius: 6px;"
        "  padding: 9px 10px;"
        "  font-weight: 600;"
        "}"
        "QPushButton:hover { background: #d07852; }"
        "QPushButton:pressed { background: #8f442f; }"
        "QPushButton:disabled { background: #596574; color: #aeb6bf; }"
    );
}

QString secondaryButtonStyle()
{
    return QStringLiteral(
        "QPushButton {"
        "  background: #40546a;"
        "  color: #ffffff;"
        "  border: 1px solid #60758b;"
        "  border-radius: 6px;"
        "  padding: 8px 10px;"
        "  font-weight: 600;"
        "}"
        "QPushButton:hover { background: #526b84; }"
    );
}

QLabel *makeSectionLabel(const QString &text)
{
    auto *label = new QLabel(text);
    label->setStyleSheet(
        "color: #d8b18b; font-size: 11px; font-weight: 700;"
        "letter-spacing: 1px; padding-top: 5px;"
    );
    return label;
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setupUi();

    connect(&socket_, &QTcpSocket::connected, this, [this]() {
        connectionLabel_->setText("Connected to TAP server");
        connectionLabel_->setStyleSheet("color:#8ed6a6; font-weight:600;");
        connectButton_->setText("Disconnect");
        appendLog("TCP connection established. Registering player...");
        sendCommand("CONNECT " + nameEdit_->text().trimmed());
    });

    connect(&socket_, &QTcpSocket::readyRead,
            this, &MainWindow::receiveLines);

    connect(&socket_, &QTcpSocket::disconnected, this, [this]() {
        connectionLabel_->setText("Disconnected");
        connectionLabel_->setStyleSheet("color:#e59b8c; font-weight:600;");
        connectButton_->setText("Connect");
        appendLog("Disconnected from TAP server.");
    });

    connect(&socket_, &QTcpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
        appendLog("Network error: " + socket_.errorString());
    });
}

void MainWindow::setupUi()
{
    setWindowTitle("TAP | The Answer Protocol");
    resize(1440, 900);
    setMinimumSize(1100, 720);

    auto *central = new QWidget(this);
    central->setObjectName("centralWidget");
    central->setStyleSheet(
        "QWidget#centralWidget { background:#151e29; color:#f1eee8; }"
        "QLabel { color:#f1eee8; }"
        "QLineEdit { background:#f3f0e9; color:#202b38;"
        " border:1px solid #8994a0; border-radius:6px; padding:9px; }"
        "QTextBrowser { background:#f1eee8; color:#263342;"
        " border:1px solid #66788a; border-radius:6px; padding:7px; }"
        "QTabWidget::pane { border:1px solid #526579; border-radius:7px; }"
        "QTabBar::tab { background:#34475b; color:#e8e5df;"
        " padding:10px 20px; margin-right:3px; border-top-left-radius:5px;"
        " border-top-right-radius:5px; }"
        "QTabBar::tab:selected { background:#b95e3e; color:white; }"
    );

    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(10);

    // Header / connection bar.
    auto *header = new QHBoxLayout;
    auto *title = new QLabel("THE ANSWER PROTOCOL");
    title->setStyleSheet("font-size:20px; font-weight:800; color:#e6c6a5;");
    nameEdit_ = new QLineEdit("traveller");
    nameEdit_->setMaximumWidth(220);
    nameEdit_->setPlaceholderText("Player name");
    connectButton_ = new QPushButton("Connect");
    connectButton_->setStyleSheet(buttonStyle());
    connectButton_->setMinimumWidth(120);
    connectionLabel_ = new QLabel("Disconnected");
    connectionLabel_->setStyleSheet("color:#e59b8c; font-weight:600;");
    header->addWidget(title);
    header->addStretch();
    header->addWidget(new QLabel("PLAYER"));
    header->addWidget(nameEdit_);
    header->addWidget(connectButton_);
    header->addWidget(connectionLabel_);
    root->addLayout(header);

    auto *columns = new QHBoxLayout;
    columns->setSpacing(10);
    columns->addWidget(buildWorldPanel(), 30);
    columns->addWidget(buildActionPanel(), 38);
    columns->addWidget(buildChatPanel(), 32);
    root->addLayout(columns, 1);

    // One chat composer at the bottom, with an explicit destination.
    auto *chatComposer = new QHBoxLayout;
    chatEdit_ = new QLineEdit;
    chatEdit_->setPlaceholderText("Write a message and choose Global, Room or Group...");
    chatComposer->addWidget(chatEdit_, 1);

    for (const QString &scope : {QString("GLOBAL"), QString("ROOM"), QString("GROUP")})
    {
        auto *button = new QPushButton(scope);
        button->setStyleSheet(scope == currentChatScope_
                                  ? buttonStyle() : secondaryButtonStyle());
        connect(button, &QPushButton::clicked, this, [this, scope]() {
            currentChatScope_ = scope;
            sendChat();
        });
        chatComposer->addWidget(button);
    }
    root->addLayout(chatComposer);

    connect(chatEdit_, &QLineEdit::returnPressed, this, &MainWindow::sendChat);

    root->addWidget(buildLogsPanel());
    setCentralWidget(central);

    connect(connectButton_, &QPushButton::clicked, this, [this]() {
        if (socket_.state() == QAbstractSocket::ConnectedState)
        {
            sendCommand("QUIT");
            socket_.disconnectFromHost();
            return;
        }

        const QString playerName = nameEdit_->text().trimmed();
        if (playerName.isEmpty() || playerName.contains(' ') || playerName.size() > 20)
        {
            QMessageBox::warning(this, "Invalid player name",
                                 "Use a name without spaces (maximum 20 characters).");
            return;
        }

        connectionLabel_->setText("Connecting...");
        socket_.connectToHost("127.0.0.1", 4242);
    });
}

QWidget *MainWindow::buildWorldPanel()
{
    auto *box = new QGroupBox("THE WORLD");
    box->setStyleSheet(panelStyle());
    auto *layout = new QVBoxLayout(box);
    layout->setSpacing(8);

    roomImage_ = new QLabel("Connect to enter the world");
    roomImage_->setAlignment(Qt::AlignCenter);
    roomImage_->setMinimumHeight(190);
    roomImage_->setMaximumHeight(260);
    roomImage_->setStyleSheet(
        "background:#101820; border:1px solid #526579;"
        "border-radius:7px; color:#aeb8c2;"
    );
    roomImage_->setScaledContents(false);
    layout->addWidget(roomImage_);

    roomName_ = new QLabel("Waiting for your arrival");
    roomName_->setStyleSheet("font-size:18px; font-weight:800; color:#e6c6a5;");
    layout->addWidget(roomName_);

    roomDescription_ = new QLabel("The room description will appear here.");
    roomDescription_->setWordWrap(true);
    roomDescription_->setStyleSheet("color:#d5d9de; font-size:12px;");
    layout->addWidget(roomDescription_);

    auto addInfo = [layout](const QString &heading, QLabel **target) {
        layout->addWidget(makeSectionLabel(heading));
        *target = new QLabel("—");
        (*target)->setWordWrap(true);
        (*target)->setTextInteractionFlags(Qt::TextSelectableByMouse);
        (*target)->setStyleSheet("color:#f1eee8; font-size:12px;");
        layout->addWidget(*target);
    };

    addInfo("EXITS", &exitsLabel_);
    addInfo("NPC CHARACTERS", &npcsLabel_);
    addInfo("ITEMS IN THIS ROOM", &itemsLabel_);
    addInfo("PLAYERS HERE", &playersLabel_);

    playerCountLabel_ = new QLabel("Players online: —");
    playerCountLabel_->setStyleSheet("color:#9fb5c9; font-size:11px;");
    layout->addWidget(playerCountLabel_);

    auto *mapButton = new QPushButton("View world map");
    mapButton->setStyleSheet(secondaryButtonStyle());
    connect(mapButton, &QPushButton::clicked, this, [this]() {
        const QString path = QCoreApplication::applicationDirPath()
                             + "/images/GAME_MAP.JPG";
        QPixmap map(path);
        if (map.isNull())
        {
            appendLog("Could not load world map: " + path);
            return;
        }
        auto *dialog = new QDialog(this);
        dialog->setWindowTitle("TAP World Map");
        auto *v = new QVBoxLayout(dialog);
        auto *image = new QLabel;
        image->setPixmap(map.scaled(900, 650, Qt::KeepAspectRatio,
                                    Qt::SmoothTransformation));
        v->addWidget(image);
        dialog->resize(940, 690);
        dialog->exec();
        dialog->deleteLater();
    });
    layout->addWidget(mapButton);
    layout->addStretch();
    return box;
}

QWidget *MainWindow::buildActionPanel()
{
    auto *box = new QGroupBox("PLAYER ACTIONS & COMMANDS");
    box->setStyleSheet(panelStyle());
    auto *layout = new QVBoxLayout(box);

    actionTabs_ = new QTabWidget;
    auto *actionsPage = new QWidget;
    auto *actionsLayout = new QVBoxLayout(actionsPage);

    auto *actionGrid = new QGridLayout;
    actionGrid->setHorizontalSpacing(10);
    actionGrid->setVerticalSpacing(8);
    actionGrid->setContentsMargins(2, 2, 2, 2);

    // Give both columns exactly the same available width.
    actionGrid->setColumnStretch(0, 1);
    actionGrid->setColumnStretch(1, 1);

    const QStringList movement = {"NORTH", "SOUTH", "EAST", "WEST"};

    for (int i = 0; i < movement.size(); ++i)
    {
        const QString direction = movement[i];

        auto *button = new QPushButton(direction);
        button->setStyleSheet(
            "QPushButton {"
            "  background: #b95e3e;"
            "  color: white;"
            "  border: 0;"
            "  border-radius: 6px;"
            "  padding: 6px 3px;"
            "  font-size: 11px;"
            "  font-weight: 700;"
            "}"
            "QPushButton:hover { background: #d07852; }"
            "QPushButton:pressed { background: #8f442f; }"
        );

        button->setMinimumWidth(0);
        button->setMinimumHeight(36);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        actionGrid->addWidget(button, i / 2, i % 2);

        connect(button, &QPushButton::clicked, this, [this, direction]() {
            const QString command = "MOVE " + direction.toLower();
            showCommandHelp(command);
            sendCommand(command);
        });
    }

    actionsLayout->addWidget(makeSectionLabel("MOVEMENT"));
    actionsLayout->addLayout(actionGrid);

    auto *interactionGrid = new QGridLayout;
    addActionButton(interactionGrid, "TALK", "TALK", 0, 0, true);
    addActionButton(interactionGrid, "LOOK", "LOOK", 0, 1, false);
    actionsLayout->addWidget(makeSectionLabel("INTERACTION"));
    actionsLayout->addLayout(interactionGrid);

    auto *playerGrid = new QGridLayout;
    addActionButton(playerGrid, "INVENTORY", "INVENTORY", 0, 0, false);
    addActionButton(playerGrid, "STATUS", "STATUS", 0, 1, false);
    addActionButton(playerGrid, "WHO", "WHO", 0, 2, false);
    actionsLayout->addWidget(makeSectionLabel("PLAYER"));
    actionsLayout->addLayout(playerGrid);

    auto *questGrid = new QGridLayout;
    addActionButton(questGrid, "QUEST", "QUEST", 0, 0, true);
    addActionButton(questGrid, "QUESTS", "QUESTS", 0, 1, false);
    addActionButton(questGrid, "COMPLETE QUEST", "QUEST", 0, 2, true);
    actionsLayout->addWidget(makeSectionLabel("QUESTS"));
    actionsLayout->addLayout(questGrid);

    auto *resourceGrid = new QGridLayout;
    addActionButton(resourceGrid, "TAKE", "TAKE", 0, 0, true);
    addActionButton(resourceGrid, "DROP", "DROP", 0, 1, true);
    actionsLayout->addWidget(makeSectionLabel("ITEMS"));
    actionsLayout->addLayout(resourceGrid);
    actionsLayout->addStretch();

    auto *commandsPage = new QWidget;
    auto *commandsLayout = new QVBoxLayout(commandsPage);
    commandsLayout->addWidget(makeSectionLabel("GROUP MANAGEMENT"));
    auto *groupGrid = new QGridLayout;
    addCommandButton(groupGrid, "CREATE", "GROUP CREATE", 0, 0, false);
    addCommandButton(groupGrid, "JOIN", "GROUP JOIN", 0, 1, true);
    addCommandButton(groupGrid, "INVITE", "GROUP INVITE", 1, 0, true);
    addCommandButton(groupGrid, "LEAVE", "GROUP LEAVE", 1, 1, false);
    commandsLayout->addLayout(groupGrid);

    commandsLayout->addWidget(makeSectionLabel("COMBAT"));
    auto *combatGrid = new QGridLayout;
    addCommandButton(combatGrid, "ATTACK", "ATTACK", 0, 0, true);
    addCommandButton(combatGrid, "DEFEND", "DEFEND", 0, 1, false);
    addCommandButton(combatGrid, "FLEE", "FLEE", 0, 2, false);
    commandsLayout->addLayout(combatGrid);
    commandsLayout->addStretch();

    actionTabs_->addTab(actionsPage, "ACTIONS");
    actionTabs_->addTab(commandsPage, "COMMANDS");
    layout->addWidget(actionTabs_, 1);

    layout->addWidget(makeSectionLabel("ARGUMENT / TARGET"));
    actionArgumentEdit_ = new QLineEdit;
    actionArgumentEdit_->setPlaceholderText("NPC, player, item or quest ID when needed");
    layout->addWidget(actionArgumentEdit_);

    commandDescription_ = new QLabel(
        "Select an action or command to see what it does and which argument it needs."
    );
    commandDescription_->setWordWrap(true);
    commandDescription_->setMinimumHeight(82);
    commandDescription_->setStyleSheet(
        "background:#e9e5dc; color:#263342; border-radius:6px;"
        "padding:10px; font-size:12px;"
    );
    layout->addWidget(commandDescription_);

    commandEdit_ = new QLineEdit;
    commandEdit_->setPlaceholderText("Raw TAP command (optional), e.g. TAKE herbs");
    auto *rawSend = new QPushButton("Send command");
    rawSend->setStyleSheet(secondaryButtonStyle());
    auto *rawRow = new QHBoxLayout;
    rawRow->addWidget(commandEdit_, 1);
    rawRow->addWidget(rawSend);
    layout->addLayout(rawRow);
    connect(rawSend, &QPushButton::clicked, this, [this]() {
        sendCommand(commandEdit_->text());
        commandEdit_->clear();
    });
    connect(commandEdit_, &QLineEdit::returnPressed, rawSend, &QPushButton::click);

    return box;
}

QWidget *MainWindow::buildChatPanel()
{
    auto *box = new QGroupBox("LIVE CHAT");
    box->setStyleSheet(panelStyle());
    auto *layout = new QVBoxLayout(box);

    auto *hint = new QLabel("Messages from Global, Room and Group channels appear here.");
    hint->setWordWrap(true);
    hint->setStyleSheet("color:#aebdca; font-size:11px;");
    layout->addWidget(hint);

    chatView_ = new QTextBrowser;
    chatView_->setOpenExternalLinks(false);
    chatView_->setPlaceholderText("No messages yet.");
    layout->addWidget(chatView_, 1);

    auto *clearButton = new QPushButton("Clear chat view");
    clearButton->setStyleSheet(secondaryButtonStyle());
    connect(clearButton, &QPushButton::clicked, chatView_, &QTextBrowser::clear);
    layout->addWidget(clearButton);
    return box;
}

QWidget *MainWindow::buildLogsPanel()
{
    logBox_ = new QGroupBox("GAME LOGS  (click to collapse)");
    logBox_->setCheckable(true);
    logBox_->setChecked(true);
    logBox_->setStyleSheet(panelStyle());
    auto *layout = new QVBoxLayout(logBox_);
    logView_ = new QTextBrowser;
    logView_->setMaximumHeight(115);
    logView_->setPlaceholderText("Connection events, server replies, movement and errors.");
    layout->addWidget(logView_);

    connect(logBox_, &QGroupBox::toggled, this, [this](bool checked) {
        logView_->setVisible(checked);
        logBox_->setMaximumHeight(checked ? 170 : 42);
    });
    return logBox_;
}

void MainWindow::addActionButton(QGridLayout *layout, const QString &label,
                                 const QString &command, int row, int column,
                                 bool needsArgument)
{
    auto *button = new QPushButton(label);
    button->setStyleSheet(buttonStyle());
    button->setMinimumHeight(38);
    layout->addWidget(button, row, column);
    connect(button, &QPushButton::clicked, this, [this, command, needsArgument]() {
        showCommandHelp(command);
        sendSelectedAction(command, needsArgument);
    });
}

void MainWindow::addCommandButton(QGridLayout *layout, const QString &label,
                                  const QString &command, int row, int column,
                                  bool needsArgument)
{
    auto *button = new QPushButton(label);
    button->setStyleSheet(label == "ATTACK"
                              ? "QPushButton{background:#9e493d;color:white;"
                                "border:0;border-radius:6px;padding:9px;font-weight:700;}"
                                "QPushButton:hover{background:#bd6254;}"
                              : buttonStyle());
    button->setMinimumHeight(40);
    layout->addWidget(button, row, column);
    connect(button, &QPushButton::clicked, this, [this, command, needsArgument]() {
        showCommandHelp(command);
        sendSelectedCommand(command, needsArgument);
    });
}

void MainWindow::sendSelectedAction(const QString &command, bool needsArgument)
{
    if (!needsArgument)
    {
        sendCommand(command);
        return;
    }

    const QString argument = actionArgumentEdit_->text().trimmed();
    if (argument.isEmpty())
    {
        commandDescription_->setText(
            "This action needs an argument. Enter an NPC, item or quest identifier "
            "in the field above, then click the action again."
        );
        actionArgumentEdit_->setFocus();
        return;
    }

    // COMPLETE QUEST is a GUI shortcut for the existing server-side QUEST operation.
    // The current server's quest IDs are "herbs" and "beast".
    sendCommand(command + " " + argument);
    actionArgumentEdit_->clear();
}

void MainWindow::sendSelectedCommand(const QString &command, bool needsArgument)
{
    if (!needsArgument)
    {
        sendCommand(command);
        return;
    }

    const QString argument = actionArgumentEdit_->text().trimmed();
    if (argument.isEmpty())
    {
        commandDescription_->setText("This command needs a target or player name.");
        actionArgumentEdit_->setFocus();
        return;
    }

    sendCommand(command + " " + argument);
    actionArgumentEdit_->clear();
}

void MainWindow::sendChat()
{
    const QString message = chatEdit_->text().trimmed();
    if (message.isEmpty())
        return;

    sendCommand("CHAT " + currentChatScope_ + " " + message);
    chatEdit_->clear();
}

void MainWindow::sendCommand(const QString &command)
{
    const QString trimmed = command.trimmed();
    if (trimmed.isEmpty())
        return;

    if (socket_.state() != QAbstractSocket::ConnectedState)
    {
        appendLog("Not connected. Command not sent: " + trimmed);
        return;
    }

    socket_.write((trimmed + "\n").toUtf8());
    appendLog(">> " + trimmed);
}

void MainWindow::receiveLines()
{
    while (socket_.canReadLine())
    {
        const QString line = QString::fromUtf8(socket_.readLine()).trimmed();
        if (!line.isEmpty())
            processServerLine(line);
    }
}

void MainWindow::processServerLine(const QString &line)
{
    appendLog("<< " + line);

    if (line.startsWith("EVT GLOBAL CHAT "))
    {
        const QString rest = line.mid(QString("EVT GLOBAL CHAT ").size());
        const int split = rest.indexOf(' ');
        appendChat("GLOBAL", split >= 0 ? rest.left(split) : "SERVER",
                   split >= 0 ? rest.mid(split + 1) : rest);
        return;
    }
    if (line.startsWith("EVT ROOM CHAT "))
    {
        const QString rest = line.mid(QString("EVT ROOM CHAT ").size());
        const int split = rest.indexOf(' ');
        appendChat("ROOM", split >= 0 ? rest.left(split) : "SERVER",
                   split >= 0 ? rest.mid(split + 1) : rest);
        return;
    }
    if (line.startsWith("EVT GROUP CHAT "))
    {
        const QString rest = line.mid(QString("EVT GROUP CHAT ").size());
        const int split = rest.indexOf(' ');
        appendChat("GROUP", split >= 0 ? rest.left(split) : "SERVER",
                   split >= 0 ? rest.mid(split + 1) : rest);
        return;
    }

    if (line.startsWith("EVT ROOM PRESENCE") ||
        line.startsWith("EVT ROOM ITEM") ||
        line.startsWith("EVT ROOM COMBAT") ||
        line.startsWith("EVT COMBAT RESPAWN") ||
        line.startsWith("EVT STATS"))
    {
        appendChat("EVENT", "WORLD", line);
        refreshRoom();
        refreshPlayerData();
        return;
    }

    if (line.startsWith("EVT GROUP"))
    {
        appendChat("GROUP EVENT", "SERVER", line);
        return;
    }

    if (line.startsWith("ERR "))
    {
        appendChat("ERROR", "SERVER", line);
        return;
    }

    if (line == "OK connected")
    {
        appendLog("Player registered successfully.");
        refreshRoom();
        refreshPlayerData();
        return;
    }

    if (line.startsWith("OK {"))
    {
        QJsonParseError error;
        const QByteArray json = line.mid(3).toUtf8();
        const QJsonDocument document = QJsonDocument::fromJson(json, &error);
        if (error.error == QJsonParseError::NoError && document.isObject())
        {
            const QJsonObject object = document.object();
            if (object.contains("room"))
            {
                updateRoomView(object);
                return;
            }

            if (object.contains("hp") || object.contains("combat"))
            {
                const int hp = object.value("hp").toInt(-1);
                const QString status = object.value("combat").toString("ready");
                appendChat("STATUS", "YOU",
                           "HP: " + QString::number(hp) + " | State: " + status);
                return;
            }

            if (object.contains("server") || object.contains("players"))
            {
                const QJsonArray roomPlayers = object.value("room").toArray();
                QStringList playerNames;
                for (const QJsonValue &player : roomPlayers)
                    playerNames << player.toString();
                playersLabel_->setText(playerNames.isEmpty()
                    ? "Nobody else is here."
                    : playerNames.join(", "));
                playerCountLabel_->setText(
                    "Players online: " + QString::number(object.value("server").toInt()));
                return;
            }

            appendChat("SERVER", "TAP", QString::fromUtf8(
                QJsonDocument(object).toJson(QJsonDocument::Compact)));
            return;
        }
    }

    if (line.startsWith("OK ["))
    {
        QJsonParseError error;
        const QJsonDocument document =
            QJsonDocument::fromJson(line.mid(3).toUtf8(), &error);
        if (error.error == QJsonParseError::NoError && document.isArray())
        {
            QStringList names;
            for (const QJsonValue &value : document.array())
                names << itemDisplayName(value.toString());
            appendChat("INVENTORY", "YOU",
                       names.isEmpty() ? "Your inventory is empty."
                                       : names.join(", "));
            return;
        }
    }

    if (line.startsWith("OK room="))
    {
        currentRoomId_ = line.mid(QString("OK room=").size()).trimmed();
        updateRoomImage(currentRoomId_);
        return;
    }

    if (line.startsWith("OK taken=") || line.startsWith("OK dropped="))
    {
        refreshRoom();
        sendCommand("INVENTORY");
        return;
    }

    if (line.startsWith("OK quest.") || line.startsWith("OK group=") ||
        line.startsWith("OK defending") || line.startsWith("OK fled"))
    {
        appendChat("RESULT", "SERVER", line.mid(3));
        if (line.startsWith("OK fled"))
            refreshRoom();
        return;
    }

    if (line.startsWith("OK "))
        appendChat("RESULT", "SERVER", line.mid(3));
}

void MainWindow::updateRoomView(const QJsonObject &data)
{
    const QJsonObject room = data.value("room").toObject();
    currentRoomId_ = room.value("id").toString();

    roomName_->setText(room.value("name").toString(roomDisplayName(currentRoomId_)));
    roomDescription_->setText(room.value("description").toString());
    updateRoomImage(currentRoomId_);

    QStringList exits;
    const QJsonArray exitArray = data.value("exits").toArray();
    for (const QJsonValue &value : exitArray)
    {
        const QStringList parts = value.toString().split(':');
        if (parts.size() == 2)
            exits << parts[0].toUpper() + "  →  " + roomDisplayName(parts[1]);
    }
    exitsLabel_->setText(exits.isEmpty() ? "No exits." : exits.join("\n"));

    QStringList npcs;
    for (const QJsonValue &value : data.value("npcs").toArray())
        npcs << npcDisplayName(value.toString());
    npcsLabel_->setText(npcs.isEmpty() ? "No NPCs in this room." : npcs.join("\n"));

    QStringList items;
    for (const QJsonValue &value : data.value("items").toArray())
    {
        if (value.isObject())
            items << itemDisplayName(value.toObject().value("id").toString());
        else
            items << itemDisplayName(value.toString());
    }
    itemsLabel_->setText(items.isEmpty() ? "No items available." : items.join("\n"));

    QStringList players;
    for (const QJsonValue &value : data.value("players").toArray())
        players << value.toString();
    playersLabel_->setText(players.isEmpty() ? "Nobody is here." : players.join(", "));
    playerCountLabel_->setText("Players in this room: " + QString::number(players.size()));
}

void MainWindow::updateRoomImage(const QString &roomId)
{
    const QString path = QCoreApplication::applicationDirPath()
                         + "/images/" + imageFileName(roomId);
    const QPixmap pixmap(path);
    if (pixmap.isNull())
    {
        roomImage_->setText("Image not found:\n" + QFileInfo(path).fileName());
        appendLog("Room image could not be loaded: " + path);
        return;
    }

    roomImage_->setPixmap(pixmap.scaled(roomImage_->size(),
                                        Qt::KeepAspectRatioByExpanding,
                                        Qt::SmoothTransformation));
}

void MainWindow::refreshRoom()
{
    if (socket_.state() == QAbstractSocket::ConnectedState)
        sendCommand("LOOK");
}

void MainWindow::refreshPlayerData()
{
    if (socket_.state() == QAbstractSocket::ConnectedState)
    {
        sendCommand("WHO");
        sendCommand("STATUS");
    }
}

void MainWindow::showCommandHelp(const QString &command)
{
    static const QHash<QString, QString> help = {
        {"LOOK", "LOOK: Refresh the current room, exits, NPCs, items and players. No argument."},
        {"MOVE north", "NORTH: Move through the north exit, if one exists."},
        {"MOVE south", "SOUTH: Move through the south exit, if one exists."},
        {"MOVE east", "EAST: Move through the east exit, if one exists."},
        {"MOVE west", "WEST: Move through the west exit, if one exists."},
        {"TALK", "TALK: Speak with an NPC in this room. Enter its ID, e.g. guide or merchant."},
        {"INVENTORY", "INVENTORY: Show the items you are carrying. No argument."},
        {"STATUS", "STATUS: Show your current HP, room and combat state. No argument."},
        {"WHO", "WHO: Show players in this room and the total online count."},
        {"QUEST", "QUEST: Check a quest. Current server quest IDs: herbs and beast."},
        {"QUESTS", "QUESTS: List the quests supported by this server."},
        {"TAKE", "TAKE: Pick up an item in this room. Enter its ID or display name."},
        {"DROP", "DROP: Drop an item from your inventory into this room."},
        {"GROUP CREATE", "CREATE: Create a group. You become its leader."},
        {"GROUP JOIN", "JOIN: Join a group after receiving an invitation. Enter the leader's username."},
        {"GROUP INVITE", "INVITE: Invite a connected player to your group. Enter their username."},
        {"GROUP LEAVE", "LEAVE: Leave your current group. No argument."},
        {"ATTACK", "ATTACK: Attack a hostile NPC in this room. Current enemy: cave_beast."},
        {"DEFEND", "DEFEND: Prepare to reduce damage from the next enemy counterattack."},
        {"FLEE", "FLEE: Escape combat and return to the starting square."}
    };

    const QString key = command.startsWith("MOVE ")
                            ? command : command;
    commandDescription_->setText(help.value(
        key, "Command: " + command + ". Check the protocol for its arguments."));
}

void MainWindow::appendLog(const QString &message)
{
    if (!logView_)
        return;
    logView_->append("[" + QDateTime::currentDateTime().toString("HH:mm:ss")
                     + "] " + message);
}

void MainWindow::appendChat(const QString &scope, const QString &sender,
                            const QString &message)
{
    if (!chatView_)
        return;
    const QString safeScope = scope.toHtmlEscaped();
    const QString safeSender = sender.toHtmlEscaped();
    const QString safeMessage = message.toHtmlEscaped();
    chatView_->append(
        "<p><span style='color:#b95e3e;font-weight:bold;'>[" + safeScope +
        "]</span> <b>" + safeSender + ":</b> " + safeMessage + "</p>");
}

QString MainWindow::roomDisplayName(const QString &roomId) const
{
    static const QHash<QString, QString> names = {
        {"square", "Village Square"}, {"inn", "Old Inn"},
        {"market", "Market"}, {"forest", "Whispering Forest"},
        {"bridge", "Old Bridge"}, {"cave", "Echo Cave"},
        {"tower", "Watch Tower"}, {"harbour", "Quiet Harbour"},
        {"garden", "Hidden Garden"}
    };
    return names.value(roomId, roomId);
}

QString MainWindow::npcDisplayName(const QString &npcId) const
{
    static const QHash<QString, QString> names = {
        {"guide", "Guide"}, {"merchant", "Merchant"},
        {"cave_beast", "Cave Beast (hostile)"}
    };
    return names.value(npcId, npcId);
}

QString MainWindow::itemDisplayName(const QString &itemId) const
{
    static const QHash<QString, QString> names = {
        {"herbs", "Healing Herbs"}, {"bread", "Fresh Bread"},
        {"old_key", "Old Key"}, {"crystal", "Blue Crystal"}
    };
    return names.value(itemId, itemId);
}

QString MainWindow::imageFileName(const QString &roomId) const
{
    static const QHash<QString, QString> images = {
        {"square", "SQUARE.JPG"}, {"inn", "INN.JPG"},
        {"market", "MARKET.JPG"}, {"forest", "FOREST.JPG"},
        {"bridge", "BRIDGE.JPG"}, {"cave", "CAVE.JPG"},
        {"tower", "TOWER.JPG"}, {"harbour", "HARBOUR.JPG"},
        {"garden", "GARDEN.JPG"}
    };
    return images.value(roomId, "GAME_MAP.JPG");
}
