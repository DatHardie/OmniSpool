#ifndef TAGRESET_H
#define TAGRESET_H

#include "taganalysis.h"

#include <OscTagResetFlow.h>

#include <QObject>
#include <QStringList>

class ReaderAction;
class ReaderConnection;

// Back to the delivery state, per tag family
namespace tagreset {

using Strategy = osc::tagreset::Strategy;

struct Plan
{
    Strategy strategy = Strategy::None;
    QStringList steps;    // what will be written
    QStringList keeps;    // what stays as it is
    QStringList blockers; // why it is not possible
    bool strongConfirm = false; // cannot be recreated
    osc::tagreset::Plan core;   // for TagResetJob

    bool possible() const { return strategy != Strategy::None && blockers.isEmpty(); }
};

Plan plan(const taganalysis::Report &report);
Plan fromCore(const osc::tagreset::Plan &plan);
// "Reset:" entry for taganalysis::describe
taganalysis::Field summary(const Plan &plan);
// One log line: tag, content, reset verdict
QString brief(const taganalysis::Report &report, const Plan &plan);
// Blocks 1 to the end in transport state
QByteArray transportImage(int tagBlocks);

} // namespace tagreset

// Runs a plan, steps from osc::tagreset::Job
class TagResetJob : public QObject
{
    Q_OBJECT

public:
    explicit TagResetJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const tagreset::Plan &plan, QString *error);
    bool isRunning() const { return m_running; }

signals:
    void progress(int done, int total);
    void finished(bool ok, const QString &error);

private:
    bool send(const osc::JobNext &next);
    void proceed(const osc::JobNext &next);
    void stop();

    ReaderConnection *m_connection;
    ReaderAction *m_action;
    osc::tagreset::Job m_job;
    int m_process = 0; // status bar token
    bool m_running = false;
};

#endif // TAGRESET_H
