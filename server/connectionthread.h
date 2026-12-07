#ifndef CONNECTIONTHREAD_H
#define CONNECTIONTHREAD_H

#include <QJsonObject>
#include <QThread>

class ConnectionThread : public QThread
{
    Q_OBJECT

public:
    ConnectionThread(quint64 id, qintptr socketDescriptor, QObject *parent);
    void send(const QByteArray &frame, bool closeAfter = false);
    void stop();

signals:
    void messageReceived(quint64 id, const QJsonObject &message);
    void connectionError(quint64 id, const QString &detail);
    void writeRequested(const QByteArray &frame, bool closeAfter);
    void stopRequested();

protected:
    void run() override;

private:
    const quint64 m_id;
    const qintptr m_socketDescriptor;
};

#endif
