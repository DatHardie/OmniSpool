#ifndef OPENPRINTTAGWRITE_H
#define OPENPRINTTAGWRITE_H

#include "frontend.h"
#include "openprinttag.h"
#include "passwordnames.h"
#include "passwordstore.h"
#include "tagidentity.h"
#include "tagprotection.h"

#include <OscOpenPrintTagFlow.h>

#include <QJsonObject>
#include <QObject>

#include <functional>
#include <optional>

class ProcessBar;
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

osc::opt::Request toCore(const Request &request);
// Errors of the data alone
// labels: field names as in the form
QStringList inputErrors(const Request &request, bool labels = false);
// none, password, lock or null
QJsonValue protectionJson(const std::optional<TagProtection> &protection);

} // namespace opt

// Writes OpenPrintTag data, sets or removes protection
// The steps come from osc::opt::WriteFlow
class OpenPrintTagWrite : public QObject
{
    Q_OBJECT

public:
    using Fetch = PasswordStore::Fetch;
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
    void proceed(const osc::FlowNext &next);
    void stop();

    ReaderConnection *m_connection;
    PasswordStore *m_store;
    PasswordNames m_names;
    Asker *m_asker;
    WriteGate *m_gate;
    ReaderAction *m_action;
    ProcessBar *m_bar;
    Fetch m_fetch;
    osc::opt::WriteFlow m_flow;
    Result m_result;
    bool m_running = false;
    int m_task = 0;
};

#endif // OPENPRINTTAGWRITE_H
