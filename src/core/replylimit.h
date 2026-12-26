#ifndef REPLYLIMIT_H
#define REPLYLIMIT_H

#include <QNetworkReply>

// Far above any real answer
inline constexpr qint64 MaxReplyBytes = 64 * 1024 * 1024;

// Aborts a longer answer; read it when finished
inline void limitReply(QNetworkReply *reply, qint64 maxBytes)
{
    QObject::connect(reply, &QNetworkReply::readyRead, reply, [reply, maxBytes] {
        if (reply->bytesAvailable() <= maxBytes)
            return;
        reply->setProperty("tooLong", true);
        reply->abort();
    });
}

inline bool isTooLong(const QNetworkReply *reply)
{
    return reply->property("tooLong").toBool();
}

#endif // REPLYLIMIT_H
