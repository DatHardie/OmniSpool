#ifndef OPENPRINTTAGWRITE_H
#define OPENPRINTTAGWRITE_H

#include "frontend.h"
#include "openprinttag.h"
#include "passwordstore.h"
#include "tagidentity.h"
#include "tagprotection.h"

#include <QJsonObject>
#include <QMap>
#include <QObject>

#include <functional>

namespace taganalysis {
struct Report;
}
class ReaderAction;
class ReaderConnection;
class WriteGate;

namespace opt {

struct Request
{
    QJsonObject main; // by field name, null removes
    QJsonObject aux;
    QJsonObject unknownMain; // hex key: hex value
    QJsonObject unknownAux;
    bool clear = false; // new spool: empty main and aux
    TagProtection protection = TagProtection::Keep;
    bool unprotectOnly = false;
    QString newInstanceUuid; // for a reused tag
    // Fields with invalid values on the read tag
    QStringList keepInvalid; // main.<name>, aux.<name>
    QString readUid;         // applies only to this tag
};

struct Plan
{
    QStringList blockers;
    QStringList warnings;
    bool initialize = false; // new layout
    bool overwrite = false;  // ask before replacing content
    QByteArray image;        // tag data after writing
    QList<int> blocks;       // to write, block 0 last
    QJsonObject main;        // as written
    QJsonObject aux;
    int auxBlock = -1;       // page pointer for protection
    bool wasProtected = false;
    bool needsPassword = false; // writes into a protected page
    bool unprotect = false;
    bool protect = false;
    bool lock = false;
    QList<int> lockBlocks;
    bool invalidateCc = false; // new layout over a valid CC
};

// Errors of the data alone
QStringList inputErrors(const Request &request);
Plan plan(const taganalysis::Report &report, const Request &request);
// none, password, lock or null
QJsonValue protectionOf(const taganalysis::Report &report);

} // namespace opt

// Writes OpenPrintTag data, sets or removes protection
class OpenPrintTagWrite : public QObject
{
    Q_OBJECT

public:
    using Fetch = std::function<void(const QString &name, PasswordStore::Fetched done)>;
    struct Result
    {
        tagid::Identity identity;
        bool initialized = false;
        int blocksWritten = 0;
        TagProtection protection = TagProtection::None; // as left behind
        QJsonObject main;
        QJsonObject aux;
        QStringList warnings;
        QString code; // empty on success
        QString message;
    };

    OpenPrintTagWrite(ReaderConnection *connection, PasswordStore *store, Asker *asker,
                      QObject *parent = nullptr);
    void setFetch(Fetch fetch) { m_fetch = std::move(fetch); }
    // passwordName: new password, or the tag's
    bool start(const opt::Request &request, const QString &passwordName = {});
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void hint(const Hint &hint);
    void finished(bool ok);

private:
    // What a failure at this step means
    enum class Stage { Prepare, Data, Protect, Optional, Last };
    struct Step
    {
        QString text;
        QByteArray data; // i15xfer request
        Stage stage = Stage::Data;
        quint8 passwordId = 0; // SET PASSWORD after GET RANDOM NUMBER
        QByteArray password;
        bool knownPassword = false; // tries the tag's known passwords
        int verifyFirst = -1; // read back
        int verifyCount = 0;
        bool fieldOff = false;
        bool checkPages = false; // compare GET NXP SYSTEM INFORMATION
    };

    void onCleared();
    void askOverwrite();
    void askLock();
    void fetchPasswords();
    void fetchKnown(QStringList names, QList<QByteArray> known);
    void buildSteps();
    void addAuth(quint8 id, const QByteArray &password, Stage stage);
    void addKnownAuth(quint8 id, Stage stage);
    QByteArray known(quint8 id) const;
    bool tryNextPassword(const Step &step);
    void addWritePassword(quint8 id, const QByteArray &password, Stage stage);
    void addVerify();
    void next();
    void onReply(const QJsonObject &response);
    void failStep(Step step, const QJsonObject &response);
    void succeed();
    void fail(const QString &code, const QString &text, bool hintAnalyse = false);
    void stop();

    ReaderConnection *m_connection;
    PasswordStore *m_store;
    Asker *m_asker;
    WriteGate *m_gate;
    ReaderAction *m_action;
    Fetch m_fetch;
    opt::Request m_request;
    QString m_passwordName;
    QString m_oldNames[2]; // link and pending before this run
    opt::Plan m_plan;
    Result m_result;
    QString m_uid;
    QByteArray m_new; // chosen password
    // The tag's possible passwords, likeliest first
    QList<QByteArray> m_readWriteKnown;
    QList<QByteArray> m_privacyKnown;
    QMap<quint8, int> m_try;  // index into the lists
    QList<quint8> m_authed;   // known passwords given since field on
    QList<Step> m_steps;
    int m_step = -1;
    QByteArray m_random;
    bool m_written = false; // tag changed
    int m_locked = 0;       // blocks locked for good
    bool m_skipLast = false;
    bool m_running = false;
    int m_task = 0;
};

#endif // OPENPRINTTAGWRITE_H
