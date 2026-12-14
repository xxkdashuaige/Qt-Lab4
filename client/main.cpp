#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QMessageBox>
#include <QProcess>
#include <QScreen>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption instancesOption(QStringLiteral("instances"),
        QStringLiteral("同时启动的客户端数（1 至 3）。"), QStringLiteral("count"),
        QStringLiteral("1"));
    QCommandLineOption indexOption(QStringLiteral("instance-index"), QString(),
                                  QStringLiteral("index"), QStringLiteral("0"));
    indexOption.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOption(instancesOption);
    parser.addOption(indexOption);
    parser.process(application);

    constexpr int MaxInstances = 3;
    bool validCount = false;
    bool validIndex = false;
    const int count = parser.value(instancesOption).toInt(&validCount);
    const int childIndex = parser.value(indexOption).toInt(&validIndex);
    if (!validCount || count < 1 || count > MaxInstances
            || !validIndex || childIndex < 0 || childIndex > MaxInstances
            || (count > 1 && childIndex != 0)) {
        parser.showHelp(2);
    }

    const int index = count > 1 ? 1 : childIndex;
    const QString nickname = index > 0 ? QStringLiteral("客户端%1").arg(index) : QString();
    MainWindow window(nullptr, nickname);
    if (index > 0) {
        const int offset = 24 + (index - 1) * 40;
        window.move(application.primaryScreen()->availableGeometry().topLeft()
                    + QPoint(offset, offset));
    }
    window.show();

    for (int next = 2; next <= count; ++next) {
        const QStringList arguments{QStringLiteral("--instance-index"), QString::number(next)};
        if (!QProcess::startDetached(application.applicationFilePath(), arguments)) {
            QMessageBox::warning(&window, QStringLiteral("启动失败"),
                                 QStringLiteral("无法启动客户端%1。").arg(next));
        }
    }
    return application.exec();
}
