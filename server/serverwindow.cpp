#include "serverwindow.h"
#include "chatui.h"
#include "protocol.h"
#include "roomserver.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

ServerWindow::ServerWindow(const QString &logPath, QWidget *parent)
    : QMainWindow(parent), m_logFile(logPath)
{
    setWindowTitle(QStringLiteral("谢兴坤的聊天室服务器"));
    resize(690, 490);
    setMinimumSize(510, 360);

    auto *surface = new QWidget;
    surface->setObjectName(QStringLiteral("chatSurface"));
    auto *layout = new QVBoxLayout(surface);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("谢兴坤的聊天室服务器"));
    title->setObjectName(QStringLiteral("title"));
    layout->addWidget(title);

    auto *controls = new QHBoxLayout;
    m_port = new QSpinBox;
    m_port->setObjectName(QStringLiteral("serverPort"));
    m_port->setRange(1, 65535);
    m_port->setValue(Chat::DefaultPort);
    m_start = new QPushButton(QStringLiteral("启动服务器"));
    m_start->setObjectName(QStringLiteral("startServer"));
    m_start->setProperty("primary", true);
    m_stop = new QPushButton(QStringLiteral("停止服务器"));
    m_stop->setObjectName(QStringLiteral("stopServer"));
    auto *portLabel = new QLabel(QStringLiteral("监听端口"));
    portLabel->setBuddy(m_port);
    controls->addWidget(portLabel);
    controls->addWidget(m_port);
    controls->addWidget(m_start);
    controls->addWidget(m_stop);
    controls->addStretch();
    layout->addLayout(controls);

    auto *statusRow = new QHBoxLayout;
    m_status = new QLabel;
    m_status->setObjectName(QStringLiteral("status"));
    m_count = new QLabel(QStringLiteral("在线 0 人"));
    statusRow->addWidget(m_status, 1);
    statusRow->addWidget(m_count);
    layout->addLayout(statusRow);

    m_log = new QPlainTextEdit;
    m_log->setObjectName(QStringLiteral("serverLog"));
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(1000);
    layout->addWidget(new QLabel(QStringLiteral("服务器日志")));
    layout->addWidget(m_log, 1);
    setCentralWidget(surface);
    ChatUi::apply(*this);
    setStopped();

    if (!logPath.isEmpty() && !m_logFile.open(QIODevice::WriteOnly | QIODevice::Append))
        appendLog(QStringLiteral("无法打开日志文件：%1").arg(m_logFile.errorString()));

    auto *room = new RoomServer;
    room->moveToThread(&m_roomThread);
    connect(&m_roomThread, &QThread::finished, room, &QObject::deleteLater);
    connect(this, &ServerWindow::startRequested, room, &RoomServer::startServer,
            Qt::QueuedConnection);
    connect(this, &ServerWindow::stopRequested, room, &RoomServer::stopServer,
            Qt::QueuedConnection);
    connect(room, &RoomServer::logAdded, this, &ServerWindow::appendLog);
    connect(room, &RoomServer::listening, this, [this](quint16 port) {
        m_port->setValue(port);
        m_status->setText(QStringLiteral("运行中 · TCP %1").arg(port));
        m_stop->setEnabled(true);
    });
    connect(room, &RoomServer::startFailed, this, [this](const QString &detail) {
        setStopped();
        m_status->setText(QStringLiteral("启动失败：%1").arg(detail));
    });
    connect(room, &RoomServer::stopped, this, &ServerWindow::setStopped);
    connect(room, &RoomServer::onlineCountChanged, this, [this](int count) {
        m_count->setText(QStringLiteral("在线 %1 人").arg(count));
    });
    connect(m_start, &QPushButton::clicked, this, [this] {
        start(static_cast<quint16>(m_port->value()));
    });
    connect(m_stop, &QPushButton::clicked, this, [this] {
        m_status->setText(QStringLiteral("正在停止…"));
        m_stop->setEnabled(false);
        emit stopRequested();
    });
    m_roomThread.start();
}

ServerWindow::~ServerWindow()
{
    m_roomThread.quit();
    m_roomThread.wait();
}

void ServerWindow::start(quint16 port)
{
    if (!m_start->isEnabled())
        return;
    if (port != 0)
        m_port->setValue(port);
    m_status->setText(QStringLiteral("正在启动…"));
    m_port->setEnabled(false);
    m_start->setEnabled(false);
    emit startRequested(port);
}

void ServerWindow::appendLog(const QString &line)
{
    m_log->appendPlainText(line);
    if (m_logFile.isOpen()) {
        m_logFile.write(line.toUtf8() + '\n');
        m_logFile.flush();
    }
}

void ServerWindow::setStopped()
{
    m_status->setText(QStringLiteral("已停止"));
    m_port->setEnabled(true);
    m_start->setEnabled(true);
    m_stop->setEnabled(false);
}
