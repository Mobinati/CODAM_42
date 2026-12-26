#pragma once

#include <QMainWindow>
#include <QTcpSocket>
#include <QJsonObject>
#include <QJsonArray>

class QLabel;
class QTextBrowser;
class QLineEdit;
class QPushButton;
class QTabWidget;
class QGroupBox;
class QVBoxLayout;
class QGridLayout;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    QTcpSocket socket_;

    QLineEdit *nameEdit_ = nullptr;
    QLineEdit *commandEdit_ = nullptr;
    QLineEdit *actionArgumentEdit_ = nullptr;
    QLineEdit *chatEdit_ = nullptr;

    QPushButton *connectButton_ = nullptr;
    QLabel *connectionLabel_ = nullptr;
    QLabel *roomImage_ = nullptr;
    QLabel *roomName_ = nullptr;
    QLabel *roomDescription_ = nullptr;
    QLabel *exitsLabel_ = nullptr;
    QLabel *npcsLabel_ = nullptr;
    QLabel *itemsLabel_ = nullptr;
    QLabel *playersLabel_ = nullptr;
    QLabel *playerCountLabel_ = nullptr;
    QLabel *commandDescription_ = nullptr;

    QTextBrowser *chatView_ = nullptr;
    QTextBrowser *logView_ = nullptr;
    QTabWidget *actionTabs_ = nullptr;
    QGroupBox *logBox_ = nullptr;

    QString currentRoomId_;
    QString currentChatScope_ = "GLOBAL";

    void setupUi();
    QWidget *buildWorldPanel();
    QWidget *buildActionPanel();
    QWidget *buildChatPanel();
    QWidget *buildLogsPanel();

    void addActionButton(QGridLayout *layout, const QString &label,
                         const QString &command, int row, int column,
                         bool needsArgument = false);
    void addCommandButton(QGridLayout *layout, const QString &label,
                          const QString &command, int row, int column,
                          bool needsArgument = false);

    void sendCommand(const QString &command);
    void sendSelectedAction(const QString &command, bool needsArgument);
    void sendSelectedCommand(const QString &command, bool needsArgument);
    void sendChat();
    void receiveLines();
    void processServerLine(const QString &line);

    void updateRoomView(const QJsonObject &data);
    void updateRoomImage(const QString &roomId);
    void refreshRoom();
    void refreshPlayerData();
    void showCommandHelp(const QString &command);
    void appendLog(const QString &message);
    void appendChat(const QString &scope, const QString &sender,
                    const QString &message);
    QString roomDisplayName(const QString &roomId) const;
    QString npcDisplayName(const QString &npcId) const;
    QString itemDisplayName(const QString &itemId) const;
    QString imageFileName(const QString &roomId) const;
};
