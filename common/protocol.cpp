#include "protocol.h"

#include <QJsonDocument>

void Chat::FrameBuffer::append(const QByteArray &bytes)
{
    m_bytes.append(bytes);
}

Chat::FrameResult Chat::FrameBuffer::take(QJsonObject &message)
{
    const auto newline = m_bytes.indexOf('\n');
    if (newline < 0)
        return m_bytes.size() > MaxFrameBytes ? FrameResult::Invalid : FrameResult::Incomplete;
    if (newline > MaxFrameBytes)
        return FrameResult::Invalid;

    const auto document = QJsonDocument::fromJson(m_bytes.left(newline));
    m_bytes.remove(0, newline + 1);
    if (!document.isObject())
        return FrameResult::Invalid;

    message = document.object();
    return FrameResult::Ready;
}

void Chat::FrameBuffer::clear()
{
    m_bytes.clear();
}

QByteArray Chat::encode(const QJsonObject &message)
{
    return QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
}
