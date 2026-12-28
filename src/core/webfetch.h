#ifndef WEBFETCH_H
#define WEBFETCH_H

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

// One file of a database from the web
class WebFetch : public QObject
{
    Q_OBJECT

public:
    using Take = std::function<bool(const QByteArray &data)>;
    // code: "http", "timeout", "network"; empty: ended or stopped
    using Done = std::function<void(const QString &code, const QString &message)>;

    explicit WebFetch(QObject *parent = nullptr);
    ~WebFetch() override;

    // take: the next piece; false: stop
    // done comes once, unless cancelled
    void start(const QUrl &url, int timeoutMs, Take take, Done done);
    void cancel();

private:
    QNetworkAccessManager *m_network;
    QPointer<QNetworkReply> m_reply;
};

#endif // WEBFETCH_H
