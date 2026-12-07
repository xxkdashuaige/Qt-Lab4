#include "mainwindow.h"
#include "serverwindow.h"

#include <QComboBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QtTest>

namespace {
template <typename T>
T &widget(QWidget &window, const char *name)
{
    auto *result = window.findChild<T *>(QLatin1String(name));
    if (!result)
        qFatal("Missing widget: %s", name);
    return *result;
}

void click(QWidget &window, const char *name)
{
    QTest::mouseClick(&widget<QPushButton>(window, name), Qt::LeftButton);
}

void join(MainWindow &client, int port, const QString &nickname)
{
    widget<QSpinBox>(client, "serverPort").setValue(port);
    widget<QLineEdit>(client, "nickname").setText(nickname);
    click(client, "joinRoom");
}

void send(MainWindow &client, const QString &text)
{
    widget<QLineEdit>(client, "message").setText(text);
    click(client, "sendMessage");
}

QString status(QWidget &window)
{
    return widget<QLabel>(window, "status").text();
}

QString history(MainWindow &client)
{
    return widget<QPlainTextEdit>(client, "history").toPlainText();
}

int rosterSize(MainWindow &client)
{
    return widget<QListWidget>(client, "members").count();
}

bool capture(QWidget &window, const QString &name)
{
    const auto path = qEnvironmentVariable("LAB4_SCREENSHOTS");
    return path.isEmpty() || (QDir().mkpath(path) && window.grab().save(QDir(path).filePath(name)));
}
}

class GuiSmoke : public QObject
{
    Q_OBJECT

private slots:
    void fullChatSession();
};

void GuiSmoke::fullChatSession()
{
    ServerWindow server;
    MainWindow alice, bob, carol;
    server.show();
    alice.show();
    bob.show();
    carol.show();
    QVERIFY(capture(alice, QStringLiteral("00-connect.png")));

    server.start(0);
    QTRY_VERIFY(status(server).startsWith(QStringLiteral("运行中")));
    const int port = widget<QSpinBox>(server, "serverPort").value();

    ServerWindow competingServer;
    competingServer.start(static_cast<quint16>(port));
    QTRY_VERIFY(status(competingServer).startsWith(QStringLiteral("启动失败")));

    join(alice, port, QStringLiteral("小林"));
    join(bob, port, QStringLiteral("小陈"));
    join(carol, port, QStringLiteral("小周"));
    QTRY_COMPARE(rosterSize(alice), 3);
    QTRY_COMPARE(rosterSize(bob), 3);
    QTRY_COMPARE(rosterSize(carol), 3);

    send(alice, QStringLiteral("大家好，三位成员已上线。"));
    QTRY_VERIFY(history(bob).contains(QStringLiteral("三位成员已上线")));
    send(bob, QStringLiteral("收到，三端都能看到广播。"));
    QTRY_COMPARE(history(alice).split('\n').size(), 2);
    QTRY_COMPARE(history(bob), history(alice));
    QTRY_COMPARE(history(carol), history(alice));
    auto &recipient = widget<QComboBox>(alice, "recipient");
    recipient.setCurrentIndex(recipient.findData(QStringLiteral("小周")));
    send(alice, QStringLiteral("这是只发给小周的消息。"));
    QTRY_VERIFY(history(alice).contains(QStringLiteral("[私聊]")));
    QTRY_VERIFY(history(carol).contains(QStringLiteral("[私聊]")));
    QVERIFY(!history(bob).contains(QStringLiteral("[私聊]")));
    QVERIFY(capture(server, QStringLiteral("01-server.png")));
    QVERIFY(capture(alice, QStringLiteral("02-alice.png")));
    QVERIFY(capture(bob, QStringLiteral("03-bob.png")));
    QVERIFY(capture(carol, QStringLiteral("04-carol.png")));

    click(carol, "leaveRoom");
    QTRY_COMPARE(status(carol), QStringLiteral("已退出聊天室"));
    QTRY_COMPARE(rosterSize(alice), 2);
    QTRY_COMPARE(rosterSize(bob), 2);
    QCOMPARE(recipient.currentData().toString(), QStringLiteral("小周"));
    send(alice, QStringLiteral("离线私聊不会广播"));
    QTRY_VERIFY(history(alice).contains(QStringLiteral("私聊对象已离线")));
    QVERIFY(!history(bob).contains(QStringLiteral("离线私聊不会广播")));
    QVERIFY(capture(alice, QStringLiteral("05-left.png")));

    click(server, "stopServer");
    QTRY_COMPARE(status(server), QStringLiteral("已停止"));
    QTRY_VERIFY(status(alice).contains(QStringLiteral("已断开")));
    QTRY_VERIFY(status(bob).contains(QStringLiteral("已断开")));
    QCOMPARE(rosterSize(alice), 0);
    QVERIFY(capture(bob, QStringLiteral("06-stopped.png")));

    click(bob, "joinRoom");
    QTRY_VERIFY(status(bob).startsWith(QStringLiteral("连接失败")));
    QVERIFY(capture(bob, QStringLiteral("07-failed.png")));

    click(server, "startServer");
    QTRY_VERIFY(status(server).startsWith(QStringLiteral("运行中")));
    click(bob, "joinRoom");
    QTRY_COMPARE(rosterSize(bob), 1);
    send(bob, QStringLiteral("服务器重新启动，已重连。"));
    QTRY_VERIFY(history(bob).contains(QStringLiteral("已重连")));
    QVERIFY(capture(bob, QStringLiteral("08-rejoined.png")));
}

QTEST_MAIN(GuiSmoke)
#include "gui_smoke.moc"
