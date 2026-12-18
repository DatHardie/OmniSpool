#ifndef SPOOLMANLINK_H
#define SPOOLMANLINK_H

#include "frontend.h"
#include "spoolmanclient.h"

#include <QObject>
#include <QStringList>

#include <functional>

// Spoolman steps shared by GUI and CLI
class SpoolmanLink : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        QString code;    // empty on success
        QString message; // last logged text
        int httpStatus = 0;
        QString version;
        QList<SpoolmanSpool> spools;
        QList<SpoolmanFilament> filaments;
        SpoolmanClient::Holder holder; // owner after a conflict
        bool moveTried = false;
        bool sent = false; // the server answered a request
        bool ok() const { return code.isEmpty(); }
    };
    using Done = std::function<void(const Result &result)>;
    // Sets user and password on client(), then next()
    using Credentials = std::function<void(std::function<void()> next)>;

    explicit SpoolmanLink(Asker *asker, QObject *parent = nullptr);

    SpoolmanClient *client() const { return m_client; }
    void setServer(const QString &text) { m_server = text; }
    QString server() const { return m_server; }
    void setUser(const QString &user) { m_user = user.trimmed(); }
    void setCredentials(Credentials credentials) { m_credentials = std::move(credentials); }
    bool isBusy() const { return m_busy; }

    static QString errorCode(SpoolmanClient::Error error);
    // Settings and keychain names of the app
    static QString urlKey() { return QStringLiteral("spoolman/url"); }
    static QString userKey() { return QStringLiteral("spoolman/user"); }
    static QString passwordKey() { return QStringLiteral("spoolman-password"); }
    static QString passwordServerKey() { return QStringLiteral("spoolman/passwordServer"); }
    // Scheme, host and port; empty if invalid
    static QString origin(const QString &server);
    // Origin the saved password was entered for
    static QString passwordServer();
    static bool passwordFits(const QString &server);
    // Why the saved password is not sent
    static QString otherServerHint();

    void check(Done done);
    void spools(bool withArchived, Done done);
    // Conflict: asks spoolman-move, then moves
    void link(int spoolId, const QString &uid, Done done);
    // Asks spoolman-unlink for all tags of the spool
    void unlink(const SpoolmanSpool &spool, Done done);
    // Spool first, then filament
    void find(const QString &uid, Done done);

signals:
    void logMessage(const QString &text);

private:
    // Server, plain http question, credentials
    void run(std::function<void()> request, Done done);
    void finish(Result result, const Done &done);
    Result fromClient(const SpoolmanClient::Result &r) const;
    void say(Result *result, const QString &text);
    void offerMove(const SpoolmanClient::Holder &holder, int spoolId, const QString &uid,
                   Done done);
    void findFilament(const QString &uid, Done done);

    SpoolmanClient *m_client;
    Asker *m_asker;
    Credentials m_credentials;
    QString m_server;
    QString m_user;
    QStringList m_plainHttpAllowed;
    QString m_lastLog; // last client text
    bool m_busy = false;
};

#endif // SPOOLMANLINK_H
