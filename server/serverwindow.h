#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QFile>
#include <QMainWindow>
#include <QThread>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class ServerWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ServerWindow(const QString &logPath = {}, QWidget *parent = nullptr);
    ~ServerWindow() override;
    void start(quint16 port);

signals:
    void startRequested(quint16 port);
    void stopRequested();

private:
    void appendLog(const QString &line);
    void setStopped();

    QThread m_roomThread;
    QFile m_logFile;
    QLabel *m_status;
    QLabel *m_count;
    QPlainTextEdit *m_log;
    QSpinBox *m_port;
    QPushButton *m_start;
    QPushButton *m_stop;
};

#endif
