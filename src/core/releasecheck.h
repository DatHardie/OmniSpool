#ifndef RELEASECHECK_H
#define RELEASECHECK_H

#include <QObject>
#include <QUrl>
#include <QVersionNumber>

class QNetworkAccessManager;
class QNetworkReply;

// Asks GitHub for OmniSpool's newest release, on request
class ReleaseCheck : public QObject
{
    Q_OBJECT

public:
    enum class Outcome { Newer, Current, NoRelease, NoVersion, Failed };

    explicit ReleaseCheck(QObject *parent = nullptr);

    static QUrl page(); // for the browser
    // Of a release tag, e.g. v1.2.0; null: none
    static QVersionNumber versionOf(const QString &tag);

    void setTimeout(int milliseconds) { m_timeoutMs = milliseconds; } // tests
    void start();

signals:
    void finished(ReleaseCheck::Outcome outcome, const QString &message);

private:
    void read(QNetworkReply *reply);

    QNetworkAccessManager *m_network;
    int m_timeoutMs = 10000;
};

#endif // RELEASECHECK_H
