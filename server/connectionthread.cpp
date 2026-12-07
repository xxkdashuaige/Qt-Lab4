#include "connectionthread.h"
#include "protocol.h"

#include <QTcpSocket>

ConnectionThread::ConnectionThread(quint64 id, qintptr socketDescriptor, QObject *parent)
    : QThread(parent), m_id(id), m_socketDescriptor(socketDescriptor)
{
}

void ConnectionThread::send(const QByteArray &frame, bool closeAfter)
{
    emit writeRequested(frame, closeAfter);
}

void ConnectionThread::stop()
{
    requestInterruption();
    emit stopRequested();
}

void ConnectionThread::run()
{
    QTcpSocket socket;
    Chat::FrameBuffer buffer;
    socket.setReadBufferSize(64 * 1024);

    connect(&socket, &QTcpSocket::disconnected, &socket, [this] { quit(); });
    connect(this, &ConnectionThread::stopRequested, &socket, [&socket] {
        socket.abort();
    }, Qt::QueuedConnection);
    connect(this, &ConnectionThread::writeRequested, &socket,
            [this, &socket](const QByteArray &frame, bool closeAfter) {
        constexpr int MaxQueuedBytes = 256 * 1024;
        if (socket.state() != QAbstractSocket::ConnectedState)
            return;
        if (socket.bytesToWrite() + frame.size() > MaxQueuedBytes
                || socket.write(frame) != frame.size()) {
            emit connectionError(m_id, QStringLiteral("写入失败或发送队列超限"));
            socket.abort();
            return;
        }
        if (closeAfter)
            socket.disconnectFromHost();
    }, Qt::QueuedConnection);
    connect(&socket, &QTcpSocket::readyRead, &socket, [this, &socket, &buffer] {
        buffer.append(socket.readAll());
        QJsonObject message;
        auto result = buffer.take(message);
        while (result == Chat::FrameResult::Ready) {
            emit messageReceived(m_id, message);
            result = buffer.take(message);
        }
        if (result == Chat::FrameResult::Invalid) {
            emit connectionError(m_id, QStringLiteral("无效或超长 JSON 帧"));
            socket.abort();
        }
    });

    if (!socket.setSocketDescriptor(m_socketDescriptor)) {
        emit connectionError(m_id, socket.errorString());
        return;
    }

    if (!isInterruptionRequested())
        exec();
}
