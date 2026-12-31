#ifndef OPENSPOOLWRITE_H
#define OPENSPOOLWRITE_H

#include "frontend.h"
#include "openspool.h"
#include "passwordnames.h"
#include "passwordstore.h"
#include "tagprotection.h"
#include "tagidentity.h"

#include <OscOpenSpoolFlow.h>

#include <QObject>

#include <functional>

class MfcNdefJob;
class ProcessBar;
class ReaderAction;
class ReaderConnection;
class WriteGate;

// Writes OpenSpool data, or removes the password
// The steps come from osc::openspool::WriteFlow
class OpenSpoolWrite : public QObject
{
    Q_OBJECT

public:
    using Protection = TagProtection;
    // Password by name; default: the store
    using Fetch = PasswordStore::Fetch;
    struct Request
    {
        OpenSpoolData data; // not for removeOnly
        Protection protection = Protection::Keep;
        QString passwordName; // new password; also tried as the current one
        bool removeOnly = false;
        // The same filament keeps fields of other programs
        bool keepsOthers = false;
        QString readUid; // the tag the data are from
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
    void proceed(const osc::FlowNext &next);
    void end(bool ok);

    ReaderConnection *m_connection;
    PasswordStore *m_store;
    PasswordNames m_names;
    Asker *m_asker;
    WriteGate *m_gate;
    MfcNdefJob *m_mfc;
    ReaderAction *m_action;
    ProcessBar *m_bar;
    Fetch m_fetch;
    osc::openspool::WriteFlow m_flow;
    Result m_result;
    bool m_running = false;
    int m_task = 0; // blocks other reader actions
};

#endif // OPENSPOOLWRITE_H
