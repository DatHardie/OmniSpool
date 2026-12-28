#include "webfetch.h"

#include "corebridge.h"

#include <OscOnline.h>

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <utility>

using namespace Qt::StringLiterals;

static constexpr qint64 MaxErrorPage = 1024 * 1024;

WebFetch::WebFetch(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{
}

WebFetch::~WebFetch()
{
    cancel();
}

void WebFetch::cancel()
{
    if (!m_reply)
        return;
    m_reply->disconnect(this);
    m_reply->abort();
    m_reply->deleteLater();
    m_reply.clear();
}

void WebFetch::start(const QUrl &url, int timeoutMs, Take take, Done done)
{
    cancel();
    QNetworkRequest request(url);
    request.setTransferTimeout(timeoutMs);
    QNetworkReply *reply = m_network->get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::readyRead, this, [this, reply, take, done] {
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
            // Never shown, only its status
            if (reply->bytesAvailable() > MaxErrorPage)
                reply->abort();
            return;
        }
        if (take(reply->readAll()))
            return;
        const Done end = done; // cancel() deletes this one
        cancel();
        end({}, {});
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, take, done, timeoutMs] {
        const Done end = done;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QNetworkReply::NetworkError error = reply->error();
        const QString reason = reply->errorString(); // for a status with the address
        const auto fail = [end](const QString &code, const QString &why) { end(code, tr("Download failed: %1").arg(why)); };
        reply->deleteLater();
        m_reply.clear();
        if (status != 0 && status != 200)
            return fail(u"http"_s, u"HTTP %1"_s.arg(status));
        if (error == QNetworkReply::OperationCanceledError || error == QNetworkReply::TimeoutError)
            return fail(u"timeout"_s, corebridge::toQString(osc::onlineText(osc::Online::TimedOut).arg(timeoutMs / 1000)));
        if (error != QNetworkReply::NoError)
            return fail(u"network"_s, reason);
        if (const QByteArray rest = reply->readAll(); !rest.isEmpty())
            take(rest);
        end({}, {});
    });
}
