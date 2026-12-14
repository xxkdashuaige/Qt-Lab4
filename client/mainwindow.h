#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "protocol.h"

#include <QMainWindow>
#include <QTcpSocket>
#include <QTimer>

class QComboBox;
class QJsonArray;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr, const QString &initialNickname = {});
    ~MainWindow() override;

private:
    enum class State { Offline, Connecting, Online, Leaving };

    void connectToRoom();
    void leaveRoom();
    void readFrames();
    void handleMessage(const QJsonObject &message);
    void sendMessage();
    void updateRoster(const QJsonArray &names);
    void setState(State state, const QString &status);
    void goOffline(const QString &status);

    QTcpSocket m_socket;
    QTimer m_connectionTimer;
    Chat::FrameBuffer m_frames;
    State m_state = State::Offline;
    QString m_nickname;
    QLineEdit *m_address;
    QLineEdit *m_name;
    QSpinBox *m_port;
    QPushButton *m_join;
    QPushButton *m_leave;
    QLabel *m_status;
    QPlainTextEdit *m_history;
    QListWidget *m_members;
    QComboBox *m_recipient;
    QLineEdit *m_message;
    QPushButton *m_send;
};
#endif // MAINWINDOW_H
