#include "serverwindow.h"

#include <QApplication>
#include <QCommandLineParser>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Lab4 聊天室服务器"));
    parser.addHelpOption();
    const QCommandLineOption portOption(QStringLiteral("port"),
                                        QStringLiteral("启动时监听指定端口，0 表示自动分配。"),
                                        QStringLiteral("port"));
    const QCommandLineOption logOption(QStringLiteral("log-file"),
                                       QStringLiteral("同时将服务器日志写入文件。"),
                                       QStringLiteral("path"));
    parser.addOption(portOption);
    parser.addOption(logOption);
    parser.process(application);

    ServerWindow window(parser.value(logOption));
    if (parser.isSet(portOption)) {
        bool valid = false;
        const auto port = parser.value(portOption).toUShort(&valid);
        if (!valid)
            parser.showHelp(2);
        window.start(port);
    }
    window.show();
    return application.exec();
}
