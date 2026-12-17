#ifndef OPENSPOOLWRITE_H
#define OPENSPOOLWRITE_H

#include "frontend.h"
#include "ntag.h"
#include "passwordstore.h"
#include "tagprotection.h"
#include "tagidentity.h"

#include <QMap>
#include <QObject>

#include <functional>

class MfcNdefJob;
class ReaderAction;
class ReaderConnection;
class WriteGate;

// Writes OpenSpool data, or removes the password
class OpenSpoolWrite : public QObject
{
    Q_OBJECT

public:
    using Protection = TagProtection;
    // Password by name; default: the store
    using Fetch = std::function<void(const QString &name, PasswordStore::Fetched done)>;
    struct Request
    {
        QByteArray message; // NDEF message, not for removeOnly
        Protection protection = Protection::Keep;
        QString passwordName; // new password; also tried as the current one
        bool removeOnly = false;
    };
    struct Result
    {
        tagid::Identity identity;
        Protection protection = Protection::None; // on success: as left behind
        QString code;    // empty on success
        QString message; // last text, for the CLI
    };

    OpenSpoolWrite(ReaderConnection *connection, PasswordStore *store, Asker *asker,
                   QObject *parent = nullptr);
    void setFetch(Fetch fetch) { m_fetch = std::move(fetch); }
    // false: not started, reason in the log
    bool start(const Request &request);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void hint(const Hint &hint);
    // All texts went through logMessage before
    void finished(bool ok);

private:
    enum class Step { Select, Inspect, Write, Protect, Unprotect, Lock };
    void startGate();
    void askLock();
    void selectTag();
    void onSelected(const QJsonObject &response);
    void startMfc();
    void fetchKeys(QStringList names, QMap<QString, QByteArray> keys,
                   std::function<void(const QMap<QString, QByteArray> &)> done);
    void onMfcFinished(bool ok, const QString &error);
    void onReply(const QJsonObject &response);
    void onInspected(const ntag::TagInfo &tag);
    void withTagPassword(std::function<void()> next);
    void sendWrite();
    void sendProtectionStep();
    void send(Step step, const QString &description, const QJsonObject &command);
    void protectedWith(const QString &name, const QString &uid);
    void stop();
    void succeed();
    // Logs text, adds the reset hint if asked
    void fail(const QString &code, const QString &text, bool resetHint = false);
    // Data is written, the protection is not changed
    void failProtection(const QString &reason);

    ReaderConnection *m_connection;
    PasswordStore *m_store;
    Asker *m_asker;
    WriteGate *m_gate;
    MfcNdefJob *m_mfc;
    ReaderAction *m_action;
    Fetch m_fetch;
    Request m_request;
    Result m_result;
    Step m_step = Step::Select;
    ntag::TagInfo m_tag;
    QByteArray m_tagPwd; // current NTAG password
    QString m_readerError; // text of the last error reply
    bool m_running = false;
    int m_task = 0; // blocks other reader actions
};

#endif // OPENSPOOLWRITE_H
