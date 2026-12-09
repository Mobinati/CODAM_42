#include "main_window.h"
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("TAP - The Answer Protocol");
    resize(1000,700);
    auto *central=new QWidget(this);
    auto *main=new QVBoxLayout(central);
    auto *connectRow=new QHBoxLayout;
    nameEdit_=new QLineEdit("traveller"); nameEdit_->setPlaceholderText("Player name");
    auto *connectButton=new QPushButton("Connect");
    statusLabel_=new QLabel("Disconnected");
    connectRow->addWidget(nameEdit_); connectRow->addWidget(connectButton); connectRow->addWidget(statusLabel_);
    main->addLayout(connectRow);

    auto *columns=new QHBoxLayout;
    roomView_=new QTextEdit; roomView_->setReadOnly(true); roomView_->setPlaceholderText("Room details appear here");
    chatView_=new QTextEdit; chatView_->setReadOnly(true); chatView_->setPlaceholderText("Chat messages");
    logView_=new QTextEdit; logView_->setReadOnly(true); logView_->setPlaceholderText("Server events and responses");
    auto *roomBox=new QGroupBox("World"); auto *roomLayout=new QVBoxLayout(roomBox); roomLayout->addWidget(roomView_);
    auto *chatBox=new QGroupBox("Chat"); auto *chatLayout=new QVBoxLayout(chatBox); chatLayout->addWidget(chatView_);
    auto *logBox=new QGroupBox("Event log"); auto *logLayout=new QVBoxLayout(logBox); logLayout->addWidget(logView_);
    columns->addWidget(roomBox,2); columns->addWidget(chatBox,2); columns->addWidget(logBox,2); main->addLayout(columns);

    auto *actions=new QHBoxLayout;
    for (const QString &cmd : QStringList{"LOOK","INVENTORY","STATUS","WHO","QUESTS","QUEST herbs","TALK guide","ATTACK cave_beast","DEFEND","FLEE"})
        addButton(actions,cmd,cmd);
    main->addLayout(actions);
    auto *moveRow=new QHBoxLayout;
    for (const QString &dir : QStringList{"north","south","east","west"}) addButton(moveRow,dir.toUpper(),"MOVE "+dir);
    main->addLayout(moveRow);

    auto *chatRow=new QHBoxLayout;
    auto *global=new QPushButton("Global chat"); auto *room=new QPushButton("Room chat");
    auto *chatInput=new QLineEdit; chatInput->setPlaceholderText("Type a message");
    chatRow->addWidget(chatInput); chatRow->addWidget(global); chatRow->addWidget(room); main->addLayout(chatRow);
    auto *commandRow=new QHBoxLayout;
    commandEdit_=new QLineEdit; commandEdit_->setPlaceholderText("Any protocol command, e.g. TAKE Healing Herbs");
    auto *sendButton=new QPushButton("Send command");
    commandRow->addWidget(commandEdit_); commandRow->addWidget(sendButton); main->addLayout(commandRow);
    setCentralWidget(central);

    connect(connectButton,&QPushButton::clicked,this,[this]{
        if (socket_.state()==QAbstractSocket::ConnectedState) return;
        socket_.connectToHost("127.0.0.1",4242);
    });
    connect(&socket_,&QTcpSocket::connected,this,[this]{
        statusLabel_->setText("Connected");
        sendCommand("CONNECT "+nameEdit_->text().trimmed());
    });
    connect(&socket_,&QTcpSocket::readyRead,this,&MainWindow::receiveLines);
    connect(&socket_,&QTcpSocket::disconnected,this,[this]{statusLabel_->setText("Disconnected");});
    connect(sendButton,&QPushButton::clicked,this,[this]{sendCommand(commandEdit_->text()); commandEdit_->clear();});
    connect(commandEdit_,&QLineEdit::returnPressed,sendButton,&QPushButton::click);
    connect(global,&QPushButton::clicked,this,[this,chatInput]{sendCommand("CHAT GLOBAL "+chatInput->text()); chatInput->clear();});
    connect(room,&QPushButton::clicked,this,[this,chatInput]{sendCommand("CHAT ROOM "+chatInput->text()); chatInput->clear();});
}

void MainWindow::addButton(QHBoxLayout *layout,const QString &label,const QString &command) {
    auto *button=new QPushButton(label);
    layout->addWidget(button);
    connect(button,&QPushButton::clicked,this,[this,command]{sendCommand(command);});
}

void MainWindow::sendCommand(const QString &command) {
    if (socket_.state()!=QAbstractSocket::ConnectedState) { logView_->append("Not connected."); return; }
    socket_.write((command.trimmed()+"\n").toUtf8());
}

void MainWindow::receiveLines() {
    while (socket_.canReadLine()) {
        QString line=QString::fromUtf8(socket_.readLine()).trimmed();
        logView_->append(line);
        if (line.contains("CHAT")) chatView_->append(line);
        if (line.startsWith("OK {") || line.startsWith("OK room=") || line.startsWith("EVT ROOM"))
            roomView_->append(line);
    }
}
