#include "releasecheck.h"

#include "corebridge.h"
#include "replylimit.h"

#include <OscOnline.h>
#include <OscRelease.h>

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

using namespace Qt::StringLiterals;

static constexpr qint64 MaxAnswer = 1024 * 1024;

ReleaseCheck::ReleaseCheck(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{
}

QUrl ReleaseCheck::page()
{
    // The firmware files lie below it
    return QUrl(corebridge::fromStd(osc::release::latest({})).section(u"/download/"_s, 0, 0));
}

QVersionNumber ReleaseCheck::versionOf(const QString &tag)
{
    return QVersionNumber::fromString(tag.startsWith(u'v', Qt::CaseInsensitive) ? tag.sliced(1) : tag);
}

void ReleaseCheck::start()
{
    const QString server = qEnvironmentVariable("OMNISPOOL_PROJECTS_URL", u"https://api.github.com/"_s); // tests
    QNetworkRequest request{QUrl(server + u"repos"_s + page().path())};
    request.setTransferTimeout(m_timeoutMs);
    request.setHeader(QNetworkRequest::UserAgentHeader, u"OmniSpool"_s); // GitHub wants one
    // Else Qt tells the system language
    request.setRawHeader("Accept-Language"_ba, "en"_ba);
    QNetworkReply *reply = m_network->get(request);
    limitReply(reply, MaxAnswer);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        read(reply);
    });
}

void ReleaseCheck::read(QNetworkReply *reply)
{
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 404) {
        emit finished(Outcome::NoRelease, tr("There is no release yet."));
        return;
    }
    const QNetworkReply::NetworkError error = reply->error();
    osc::Text network;
    if (status == 0 || status == 200) { // others say enough
        if (error == QNetworkReply::OperationCanceledError || error == QNetworkReply::TimeoutError)
            network = osc::onlineText(osc::Online::TimedOut).arg(m_timeoutMs / 1000);
        else if (error != QNetworkReply::NoError)
            network = corebridge::shown(reply->errorString());
    }
    if (const osc::Text problem = osc::release::answerError(false, status, network); !problem.isEmpty()) {
        emit finished(Outcome::Failed, corebridge::toQString(problem));
        return;
    }
    const QVersionNumber found =
        versionOf(QJsonDocument::fromJson(reply->readAll()).object().value("tag_name"_L1).toString());
    const QVersionNumber own = versionOf(QCoreApplication::applicationVersion());
    if (found.isNull())
        emit finished(Outcome::NoVersion, tr("The latest release tells no version."));
    else if (found.normalized() > own.normalized()) // 1.0 is 1.0.0
        //: %1 = version number, e.g. 0.1.0
        emit finished(Outcome::Newer, tr("Version %1 is available.").arg(found.toString()));
    else
        //: %1 = version number, e.g. 0.0.1
        emit finished(Outcome::Current, tr("The latest release is version %1: no update needed.").arg(found.toString()));
}
