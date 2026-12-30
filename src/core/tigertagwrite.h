#ifndef TIGERTAGWRITE_H
#define TIGERTAGWRITE_H

#include "frontend.h"
#include "tagidentity.h"
#include "tigertag.h"

#include <OscTigerTagFlow.h>

#include <QObject>

class PasswordStore;
class ReaderAction;
class ReaderConnection;
class WriteGate;

// Writes a TigerTag or TigerTag+
// The steps come from osc::tigertag::WriteFlow
class TigerTagWrite : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        tagid::Identity identity;
        tigertag::Data data; // as written
        QString code;        // empty on success
        QString message;     // last text, for the CLI
    };

    TigerTagWrite(ReaderConnection *connection, PasswordStore *store, Asker *asker, QObject *parent = nullptr);
    // No timestamp: now. false: not started, see log
    // keepsPair: the same filament keeps time and number
    bool start(tigertag::Data data, bool keepsPair = false);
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
    Asker *m_asker;
    WriteGate *m_gate;
    ReaderAction *m_action;
    osc::tigertag::WriteFlow m_flow;
    Result m_result;
    bool m_running = false;
    int m_task = 0; // blocks other reader actions
};

#endif // TIGERTAGWRITE_H
