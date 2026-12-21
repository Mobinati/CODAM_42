#pragma once
#include <QMainWindow>
#include <QTcpSocket>
#include <QTextEdit>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QHBoxLayout>

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent=nullptr);
private:
    QTcpSocket socket_;
    QTextEdit *logView_;
    QTextEdit *chatView_;
    QTextEdit *roomView_;
    QLineEdit *commandEdit_;
    QLineEdit *nameEdit_;
    QLabel *statusLabel_;
    void sendCommand(const QString &command);
    void receiveLines();
    void addButton(QHBoxLayout *layout, const QString &label, const QString &command);
};
