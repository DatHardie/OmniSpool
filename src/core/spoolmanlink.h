#ifndef SPOOLMANLINK_H
#define SPOOLMANLINK_H

#include "frontend.h"
#include "spoolmanclient.h"

#include <QObject>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class SecretBackend;

namespace taganalysis {
struct Report;
}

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
        QStringList locations; // see osc::spoolman::knownLocations()
        SpoolmanClient::Holder holder; // owner after a conflict
        bool moveTried = false;
        bool sent = false; // answered, or something may be saved
        double remaining = 0; // g, after weigh()
        osc::spoolman::Offer offer; // if the tag has no owner
        int spoolId = 0; // linked or created, even if not linked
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
    // Without them no login is sent
    void setCredentials(Credentials credentials) { m_credentials = std::move(credentials); }
    // Login for server(), then next(); for setCredentials()
    // typed: password of this call; hintEnd: how given
    void login(SecretBackend *secrets, const std::optional<QString> &typed, const QString &hintEnd,
               std::function<void()> next);
    // Why login() could not read the saved password
    QString loginError() const { return m_loginError; }
    // Runs the credentials, then next()
    void prepareLogin(std::function<void()> next);
    // login() will get a password for server()
    void setPasswordTyped(bool typed) { m_passwordTyped = typed; }
    // No keychain needed from now on
    void setPassword(const QString &password);
    bool isBusy() const { return m_busy; }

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
    // name: of the spool, for the question
    void link(int spoolId, const QString &uid, Done done, const QString &name = {});
    // scale: with the reel; both in g
    void weigh(const SpoolmanSpool &spool, double scale, double emptySpool, Done done);
    // Empty: asks spoolman-empty, then archives it
    void retire(const SpoolmanSpool &spool, Done done);
    // None known is no error
    void locations(Done done);
    // Changes nothing else; empty: none
    void relocate(int spoolId, const QString &location, Done done);
    // The tag's owner, else what fits; changes nothing
    void offer(const taganalysis::Report &tag, Done done);
    // Tried again: the same offer; weight 0: unknown
    void create(osc::spoolman::Offer &offer, const osc::spoolman::Choice &choice, double weight, Done done);
    // Asks spoolman-unlink for all tags of the spool
    void unlink(const SpoolmanSpool &spool, Done done);
    // Spool first, then filament
    void find(const QString &uid, Done done);

signals:
    void logMessage(const QString &text);

private:
    using Flow = osc::spoolman::Flow;

    bool sendsLogin(bool typed) const { return typed || passwordFits(m_server); }

    // Server, then the flow to its end
    void run(const std::shared_ptr<Flow> &flow, const Done &done);
    void step(const std::shared_ptr<Flow> &flow, const Flow::Next &next, const Done &done);

    SpoolmanClient *m_client;
    Asker *m_asker;
    Credentials m_credentials;
    QString m_server;
    QString m_user;
    std::vector<std::string> m_plainHttpAllowed;
    bool m_passwordKnown = false;
    bool m_passwordTyped = false;
    QString m_loginError;
    QString m_toldLoginError; // once until it is read
    QString m_hintedServer; // password hint shown for it
    bool m_busy = false;
};

#endif // SPOOLMANLINK_H
