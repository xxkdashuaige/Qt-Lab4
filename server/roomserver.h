#ifndef ROOMSERVER_H
#define ROOMSERVER_H

#include <QJsonObject>
#include <QMap>
#include <QSemaphore>
#include <QTcpServer>

class ConnectionThread;

class RoomServer : public QTcpServer
{
    Q_OBJECT

public:
    explicit RoomServer(QObject *parent = nullptr);
    ~RoomServer() override;

public slots:
    void startServer(quint16 port);
    void stopServer();

signals:
    void listening(quint16 port);
    void startFailed(const QString &detail);
    void stopped();
    void logAdded(const QString &message);
    void onlineCountChanged(int count);

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private:
    struct Peer {
        ConnectionThread *thread;
        QString name;
        bool closing = false;
    };

    void handleMessage(quint64 id, const QJsonObject &message);
    void finishConnection(quint64 id);
    void updateRoster();
    void sendError(Peer &peer, const QString &detail, bool closeAfter = false);
    void finishStopIfIdle();
    void log(const QString &message);

    static constexpr int MaxClients = 32;
    QSemaphore m_capacity{MaxClients};
    QMap<quint64, Peer> m_peers;
    quint64 m_nextPeer = 0;
    quint64 m_nextMessage = 0;
    bool m_stopping = false;
};

#endif
