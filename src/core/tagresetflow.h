#ifndef TAGRESETFLOW_H
#define TAGRESETFLOW_H

#include "frontend.h"
#include "passwordnames.h"
#include "taganalysis.h"
#include "tagreset.h"

#include <OscTagResetFlow.h>

#include <QObject>

class PasswordStore;
class ProcessBar;
class ReaderAction;
class ReaderConnection;
class TagResetJob;
class WriteGate;

// Analysis, reset plan, question, reset
// The order and texts come from osc::tagreset::Flow
class TagResetFlow : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        taganalysis::Report report;
        tagreset::Plan plan;
        QString code;    // empty on success
        QString message; // final text, also on success
        QStringList warnings; // on success, also sent as stepMessage()
    };

    // passwords may be null
    TagResetFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                 QObject *parent = nullptr);
    // expectedUid: refuse when another tag lies there
    bool start(const QString &expectedUid, QString *error);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void analysed(const taganalysis::Report &report, const tagreset::Plan &plan);
    // Steps of the reset itself
    void stepMessage(const QString &text);
    void finished(bool ok, const QString &error);

private:
    std::vector<osc::Text> check(const taganalysis::Report &report);
    void proceed(const osc::FlowNext &next);
    void run(const osc::FlowNext &next);

    ReaderConnection *m_connection;
    PasswordStore *m_store;
    PasswordNames m_names;
    WriteGate *m_gate;
    TagResetJob *m_job;
    ReaderAction *m_action; // commands of the flow
    ProcessBar *m_bar;      // of them
    Asker *m_asker;
    osc::tagreset::Flow m_flow;
    QString m_gateText; // last line of the gate
    Result m_result;
    bool m_running = false;
    int m_task = 0; // status bar token of m_action
};

#endif // TAGRESETFLOW_H
