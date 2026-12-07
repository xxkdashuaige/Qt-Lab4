#include "roomserver.h"
#include "connectionthread.h"
#include "protocol.h"

#include <QDateTime>
#include <QJsonArray>
#include <QTcpSocket>
#include <QTimer>
#include <algorithm>

RoomServer::RoomServer(QObject *parent) : QTcpServer(parent)
{
}

RoomServer::~RoomServer()
{
    close();
    for (const auto &peer : m_peers)
        peer.thread->stop();
    for (const auto &peer : m_peers)
        peer.thread->wait();
}

void RoomServer::startServer(quint16 port)
{
    if (isListening() || m_stopping)
        return;
    if (!listen(QHostAddress::AnyIPv4, port)) {
        log(QStringLiteral("启动失败：%1").arg(errorString()));
        emit startFailed(errorString());
        return;
    }
    log(QStringLiteral("开始监听 TCP 端口 %1").arg(serverPort()));
    emit listening(serverPort());
}

void RoomServer::stopServer()
{
    if (!isListening() || m_stopping)
        return;
    m_stopping = true;
    close();
    log(QStringLiteral("正在停止服务，关闭 %1 条连接").arg(m_peers.size()));
    for (const auto &peer : m_peers)
        peer.thread->stop();
    finishStopIfIdle();
}

void RoomServer::incomingConnection(qintptr socketDescriptor)
{
    if (!m_capacity.tryAcquire()) {
        QTcpSocket rejected;
        if (rejected.setSocketDescriptor(socketDescriptor))
            rejected.abort();
        log(QStringLiteral("连接已满，拒绝新连接（上限 %1）").arg(MaxClients));
        return;
    }

    const auto id = ++m_nextPeer;
    auto *thread = new ConnectionThread(id, socketDescriptor, this);
    m_peers.insert(id, {thread, {}, false});
    connect(thread, &ConnectionThread::messageReceived,
            this, &RoomServer::handleMessage, Qt::QueuedConnection);
    connect(thread, &ConnectionThread::connectionError, this,
            [this](quint64 peerId, const QString &detail) {
        log(QStringLiteral("连接 #%1：%2").arg(peerId).arg(detail));
    }, Qt::QueuedConnection);
    connect(thread, &QThread::finished, this, [this, id] {
        finishConnection(id);
    }, Qt::QueuedConnection);

    log(QStringLiteral("接受连接 #%1").arg(id));
    thread->start();
    QTimer::singleShot(10000, this, [this, id] {
        auto peer = m_peers.find(id);
        if (peer != m_peers.end() && peer->name.isEmpty() && !peer->closing) {
            log(QStringLiteral("连接 #%1 登录超时").arg(id));
            sendError(peer.value(), QStringLiteral("登录超时"), true);
        }
    });
}

void RoomServer::handleMessage(quint64 id, const QJsonObject &message)
{
    auto current = m_peers.find(id);
    if (m_stopping || current == m_peers.end() || current->closing)
        return;

    auto &peer = current.value();
    const auto type = message.value(QStringLiteral("type")).toString();
    if (peer.name.isEmpty()) {
        const auto name = message.value(QStringLiteral("name")).toString().trimmed();
        const bool hasControl = std::any_of(name.cbegin(), name.cend(), [](QChar ch) {
            return ch.category() == QChar::Other_Control;
        });
        if (type != QStringLiteral("login") || name.isEmpty()
                || name.size() > Chat::MaxNicknameLength || hasControl) {
            sendError(peer, QStringLiteral("请使用有效昵称登录"), true);
            return;
        }
        for (const auto &existing : m_peers) {
            if (existing.name.compare(name, Qt::CaseInsensitive) == 0) {
                sendError(peer, QStringLiteral("昵称已被使用，请换一个昵称"), true);
                return;
            }
        }
        peer.name = name;
        peer.thread->send(Chat::encode({{QStringLiteral("type"), QStringLiteral("welcome")}}));
        log(QStringLiteral("加入：%1（连接 #%2）").arg(name).arg(id));
        updateRoster();
        return;
    }

    if (type == QStringLiteral("logout")) {
        peer.closing = true;
        peer.thread->stop();
        return;
    }
    const bool privateMessage = type == QStringLiteral("private");
    if (!privateMessage && type != QStringLiteral("broadcast")) {
        sendError(peer, QStringLiteral("未知的消息类型"));
        return;
    }
    const auto text = message.value(QStringLiteral("text")).toString().trimmed();
    if (text.isEmpty() || text.size() > Chat::MaxMessageLength) {
        sendError(peer, QStringLiteral("消息为空或长度超过限制"));
        return;
    }

    auto target = m_peers.end();
    if (privateMessage) {
        const auto recipient = message.value(QStringLiteral("to")).toString();
        for (auto it = m_peers.begin(); it != m_peers.end(); ++it) {
            if (!it->closing && !it->name.isEmpty() && it->name == recipient) {
                target = it;
                break;
            }
        }
        if (target == m_peers.end() || target == current) {
            sendError(peer, QStringLiteral("私聊对象已离线或无效"));
            return;
        }
    }

    const auto sequence = ++m_nextMessage;
    QJsonObject delivery{{QStringLiteral("type"), type},
                         {QStringLiteral("from"), peer.name},
                         {QStringLiteral("text"), text},
                         {QStringLiteral("id"), QString::number(sequence)}};
    if (privateMessage)
        delivery.insert(QStringLiteral("to"), target->name);
    const auto frame = Chat::encode(delivery);
    if (privateMessage) {
        peer.thread->send(frame);
        target->thread->send(frame);
        log(QStringLiteral("私聊 #%1：%2 → %3").arg(sequence).arg(peer.name, target->name));
        return;
    }

    int recipients = 0;
    for (const auto &member : m_peers) {
        if (member.closing || member.name.isEmpty())
            continue;
        member.thread->send(frame);
        ++recipients;
    }
    log(QStringLiteral("广播 #%1：%2，投递 %3 人").arg(sequence).arg(peer.name).arg(recipients));
}

void RoomServer::finishConnection(quint64 id)
{
    auto it = m_peers.find(id);
    if (it == m_peers.end())
        return;
    const auto name = it->name;
    auto *thread = it->thread;
    m_peers.erase(it);
    m_capacity.release();
    thread->wait();
    thread->deleteLater();

    if (name.isEmpty()) {
        log(QStringLiteral("连接 #%1 关闭（未登录）").arg(id));
    } else {
        log(QStringLiteral("离开：%1（连接 #%2）").arg(name).arg(id));
        if (!m_stopping)
            updateRoster();
    }
    finishStopIfIdle();
}

void RoomServer::updateRoster()
{
    QJsonArray names;
    for (const auto &peer : m_peers) {
        if (!peer.closing && !peer.name.isEmpty())
            names.append(peer.name);
    }
    const auto frame = Chat::encode({{QStringLiteral("type"), QStringLiteral("roster")},
                                     {QStringLiteral("names"), names}});
    for (const auto &peer : m_peers) {
        if (!peer.closing && !peer.name.isEmpty())
            peer.thread->send(frame);
    }
    emit onlineCountChanged(names.size());
}

void RoomServer::sendError(Peer &peer, const QString &detail, bool closeAfter)
{
    peer.closing = closeAfter;
    peer.thread->send(Chat::encode({{QStringLiteral("type"), QStringLiteral("error")},
                                    {QStringLiteral("detail"), detail}}), closeAfter);
}

void RoomServer::finishStopIfIdle()
{
    if (m_stopping && m_peers.isEmpty()) {
        m_stopping = false;
        emit onlineCountChanged(0);
        log(QStringLiteral("服务器已停止"));
        emit stopped();
    }
}

void RoomServer::log(const QString &message)
{
    emit logAdded(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz  ")) + message);
}
