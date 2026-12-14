#include "mainwindow.h"
#include "chatui.h"

#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent, const QString &initialNickname) : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Lab4多线程聊天室"));
    resize(640, 470);
    setMinimumSize(520, 390);

    auto *surface = new QWidget;
    surface->setObjectName(QStringLiteral("chatSurface"));
    auto *layout = new QVBoxLayout(surface);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(8);

    auto *title = new QLabel(QStringLiteral("多线程聊天室"));
    title->setObjectName(QStringLiteral("title"));
    layout->addWidget(title);

    auto *connection = new QGroupBox(QStringLiteral("连接设置"));
    auto *fields = new QGridLayout(connection);
    m_address = new QLineEdit(QStringLiteral("127.0.0.1"));
    m_address->setObjectName(QStringLiteral("serverAddress"));
    m_port = new QSpinBox;
    m_port->setObjectName(QStringLiteral("serverPort"));
    m_port->setRange(1, 65535);
    m_port->setValue(Chat::DefaultPort);
    m_name = new QLineEdit;
    m_name->setObjectName(QStringLiteral("nickname"));
    m_name->setMaxLength(Chat::MaxNicknameLength);
    m_name->setText(initialNickname);
    m_join = new QPushButton(QStringLiteral("加入聊天室"));
    m_join->setObjectName(QStringLiteral("joinRoom"));
    m_join->setProperty("primary", true);
    m_leave = new QPushButton(QStringLiteral("退出"));
    m_leave->setObjectName(QStringLiteral("leaveRoom"));
    const QList<QPair<QString, QWidget *>> settings{
        {QStringLiteral("服务器地址"), m_address},
        {QStringLiteral("端口"), m_port},
        {QStringLiteral("昵称"), m_name}
    };
    for (int column = 0; column < settings.size(); ++column) {
        auto *label = new QLabel(settings.at(column).first);
        label->setBuddy(settings.at(column).second);
        fields->addWidget(label, 0, column);
        fields->addWidget(settings.at(column).second, 1, column);
    }
    fields->addWidget(m_join, 1, 3);
    fields->addWidget(m_leave, 1, 4);
    fields->setColumnStretch(0, 2);
    fields->setColumnStretch(2, 1);
    layout->addWidget(connection);

    m_status = new QLabel;
    m_status->setObjectName(QStringLiteral("status"));
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    auto *panels = new QHBoxLayout;
    auto *chat = new QGroupBox(QStringLiteral("聊天记录"));
    auto *chatLayout = new QVBoxLayout(chat);
    m_history = new QPlainTextEdit;
    m_history->setObjectName(QStringLiteral("history"));
    m_history->setReadOnly(true);
    m_history->setMaximumBlockCount(500);
    chatLayout->addWidget(m_history);
    panels->addWidget(chat, 4);
    auto *online = new QGroupBox(QStringLiteral("在线成员"));
    auto *memberLayout = new QVBoxLayout(online);
    m_members = new QListWidget;
    m_members->setObjectName(QStringLiteral("members"));
    m_members->setMinimumWidth(115);
    memberLayout->addWidget(m_members);
    panels->addWidget(online, 1);
    layout->addLayout(panels, 1);

    auto *compose = new QHBoxLayout;
    m_recipient = new QComboBox;
    m_recipient->setObjectName(QStringLiteral("recipient"));
    m_recipient->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_recipient->setMinimumContentsLength(9);
    m_message = new QLineEdit;
    m_message->setObjectName(QStringLiteral("message"));
    m_message->setPlaceholderText(QStringLiteral("输入消息"));
    m_message->setMaxLength(Chat::MaxMessageLength);
    m_send = new QPushButton(QStringLiteral("发送"));
    m_send->setObjectName(QStringLiteral("sendMessage"));
    m_send->setProperty("primary", true);
    compose->addWidget(m_recipient);
    compose->addWidget(m_message, 1);
    compose->addWidget(m_send);
    layout->addLayout(compose);
    setCentralWidget(surface);
    ChatUi::apply(*this);

    connect(m_join, &QPushButton::clicked, this, &MainWindow::connectToRoom);
    connect(m_name, &QLineEdit::returnPressed, this, &MainWindow::connectToRoom);
    connect(m_leave, &QPushButton::clicked, this, &MainWindow::leaveRoom);
    connect(m_send, &QPushButton::clicked, this, &MainWindow::sendMessage);
    connect(m_message, &QLineEdit::returnPressed, this, &MainWindow::sendMessage);
    connect(&m_socket, &QTcpSocket::connected, this, [this] {
        m_status->setText(QStringLiteral("已连接，正在登录…"));
        m_socket.write(Chat::encode({{QStringLiteral("type"), QStringLiteral("login")},
                                    {QStringLiteral("name"), m_nickname}}));
    });
    connect(&m_socket, &QTcpSocket::readyRead, this, &MainWindow::readFrames);
    connect(&m_socket, &QTcpSocket::disconnected, this, [this] {
        if (m_state == State::Leaving)
            goOffline(QStringLiteral("已退出聊天室"));
        else if (m_state != State::Offline)
            goOffline(QStringLiteral("服务器连接已断开，可重新加入"));
    });
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(&m_socket, &QTcpSocket::errorOccurred, this,
#else
    connect(&m_socket, QOverload<QAbstractSocket::SocketError>::of(&QTcpSocket::error), this,
#endif
            [this](QAbstractSocket::SocketError error) {
        if (m_state == State::Offline || m_state == State::Leaving)
            return;
        if (error == QAbstractSocket::RemoteHostClosedError)
            return;
        const auto prefix = m_state == State::Connecting ? QStringLiteral("连接失败：")
                                                         : QStringLiteral("连接中断：");
        goOffline(prefix + m_socket.errorString());
    });
    m_socket.setReadBufferSize(64 * 1024);
    m_connectionTimer.setSingleShot(true);
    connect(&m_connectionTimer, &QTimer::timeout, this, [this] {
        if (m_state == State::Leaving)
            goOffline(QStringLiteral("已退出聊天室"));
        else
            goOffline(QStringLiteral("连接或登录超时，请检查服务器地址及端口"));
    });
    goOffline(QStringLiteral("尚未连接"));
    if (!initialNickname.isEmpty())
        setWindowTitle(QStringLiteral("Lab4 多线程聊天室 · %1").arg(initialNickname));
    m_name->setFocus();
}

MainWindow::~MainWindow()
{
    m_socket.disconnect(this);
    m_socket.abort();
}

void MainWindow::connectToRoom()
{
    if (m_state != State::Offline)
        return;
    const auto address = m_address->text().trimmed();
    m_nickname = m_name->text().trimmed();
    if (address.isEmpty() || m_nickname.isEmpty()) {
        m_status->setText(QStringLiteral("请输入服务器地址和昵称"));
        return;
    }
    m_frames.clear();
    setState(State::Connecting, QStringLiteral("正在连接…"));
    m_connectionTimer.start(6000);
    m_socket.connectToHost(address, static_cast<quint16>(m_port->value()));
}

void MainWindow::leaveRoom()
{
    if (m_state == State::Connecting) {
        goOffline(QStringLiteral("已取消连接"));
    } else if (m_state == State::Online) {
        setState(State::Leaving, QStringLiteral("正在退出…"));
        m_socket.write(Chat::encode({{QStringLiteral("type"), QStringLiteral("logout")}}));
        m_connectionTimer.start(2000);
        m_socket.disconnectFromHost();
    }
}

void MainWindow::readFrames()
{
    m_frames.append(m_socket.readAll());
    QJsonObject message;
    auto result = m_frames.take(message);
    while (m_state != State::Offline && result == Chat::FrameResult::Ready) {
        handleMessage(message);
        result = m_frames.take(message);
    }
    if (result == Chat::FrameResult::Invalid && m_state != State::Offline)
        goOffline(QStringLiteral("服务器发送了无效数据"));
}

void MainWindow::handleMessage(const QJsonObject &message)
{
    const auto type = message.value(QStringLiteral("type")).toString();
    if (type == QStringLiteral("error")) {
        const auto detail = message.value(QStringLiteral("detail")).toString();
        if (m_state == State::Connecting)
            goOffline(QStringLiteral("登录失败：%1").arg(detail));
        else
            m_history->appendPlainText(QStringLiteral("系统提示 · %1").arg(detail));
        return;
    }
    if (type == QStringLiteral("welcome") && m_state == State::Connecting) {
        m_connectionTimer.stop();
        m_history->clear();
        setState(State::Online, QStringLiteral("在线 · %1").arg(m_nickname));
        setWindowTitle(QStringLiteral("Lab4 聊天室 · %1").arg(m_nickname));
        m_message->setFocus();
        return;
    }
    if (m_state != State::Online)
        return;

    if (type == QStringLiteral("roster")) {
        updateRoster(message.value(QStringLiteral("names")).toArray());
    } else if (type == QStringLiteral("broadcast") || type == QStringLiteral("private")) {
        const auto sender = message.value(QStringLiteral("from")).toString();
        const auto text = message.value(QStringLiteral("text")).toString();
        const auto recipient = message.value(QStringLiteral("to")).toString();
        if (type == QStringLiteral("private"))
            m_history->appendPlainText(QStringLiteral("[私聊] %1 → %2：%3").arg(sender, recipient, text));
        else
            m_history->appendPlainText(QStringLiteral("%1：%2").arg(sender, text));
    }
}

void MainWindow::sendMessage()
{
    const auto text = m_message->text().trimmed();
    if (m_state != State::Online || text.isEmpty())
        return;
    const auto recipient = m_recipient->currentData().toString();
    QJsonObject message{{QStringLiteral("text"), text}};
    if (recipient.isEmpty()) {
        message.insert(QStringLiteral("type"), QStringLiteral("broadcast"));
    } else {
        message.insert(QStringLiteral("type"), QStringLiteral("private"));
        message.insert(QStringLiteral("to"), recipient);
    }
    const auto frame = Chat::encode(message);
    if (m_socket.bytesToWrite() + frame.size() > 256 * 1024) {
        m_history->appendPlainText(QStringLiteral("系统提示 · 发送队列已满，请稍后重试"));
        return;
    }
    if (m_socket.write(frame) == frame.size())
        m_message->clear();
}

void MainWindow::updateRoster(const QJsonArray &names)
{
    const auto selected = m_recipient->currentData().toString();
    m_members->clear();
    m_recipient->clear();
    m_recipient->addItem(QStringLiteral("所有人"), QString());
    for (const auto &value : names) {
        const auto name = value.toString();
        if (name == m_nickname) {
            m_members->addItem(QStringLiteral("%1（我）").arg(name));
        } else {
            m_members->addItem(name);
            m_recipient->addItem(name, name);
        }
    }
    const int index = m_recipient->findData(selected);
    if (index >= 0) {
        m_recipient->setCurrentIndex(index);
    } else if (!selected.isEmpty() && m_state == State::Online) {
        // An offline private target must not silently turn a draft into a broadcast.
        m_recipient->addItem(QStringLiteral("%1（已离线）").arg(selected), selected);
        m_recipient->setCurrentIndex(m_recipient->count() - 1);
    }
}

void MainWindow::setState(State state, const QString &status)
{
    m_state = state;
    const bool offline = state == State::Offline;
    const bool online = state == State::Online;
    m_status->setText(status);
    m_address->setEnabled(offline);
    m_port->setEnabled(offline);
    m_name->setEnabled(offline);
    m_join->setEnabled(offline);
    m_leave->setEnabled(online || state == State::Connecting);
    m_leave->setText(state == State::Connecting ? QStringLiteral("取消") : QStringLiteral("退出"));
    m_recipient->setEnabled(online);
    m_message->setEnabled(online);
    m_send->setEnabled(online);
}

void MainWindow::goOffline(const QString &status)
{
    setState(State::Offline, status);
    m_socket.abort();
    m_connectionTimer.stop();
    m_frames.clear();
    updateRoster({});
    setWindowTitle(QStringLiteral("Lab4 多线程聊天室"));
}
