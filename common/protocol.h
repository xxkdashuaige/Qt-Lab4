#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QByteArray>
#include <QJsonObject>

namespace Chat {
constexpr int DefaultPort = 45454;
constexpr int MaxFrameBytes = 16 * 1024;
constexpr int MaxNicknameLength = 24;
constexpr int MaxMessageLength = 1000;

enum class FrameResult { Incomplete, Ready, Invalid };

class FrameBuffer
{
public:
    void append(const QByteArray &bytes);
    FrameResult take(QJsonObject &message);
    void clear();

private:
    QByteArray m_bytes;
};

QByteArray encode(const QJsonObject &message);
}

#endif
