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

// passwordSaved: one may fit an NFC-V tag
Plan plan(const taganalysis::Report &report, bool passwordSaved = false);
Plan fromCore(const osc::tagreset::Plan &plan);
// "Reset:" entry for taganalysis::describe
osc::tagreport::Field summary(const Plan &plan);

} // namespace tagreset

// Runs a plan, steps from osc::tagreset::Job
// NFC-V tags: TagResetFlow
class TagResetJob : public QObject
{
    Q_OBJECT

public:
    explicit TagResetJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const tagreset::Plan &plan, QString *error);
    bool isRunning() const { return m_running; }
    static QString processName();
    // After a failure, may be empty
    QString errorCode() const { return m_errorCode; }

signals:
    void finished(bool ok, const QString &error);

private:
    bool send(const osc::JobNext &next);
    void proceed(const osc::JobNext &next);
    void stop();

    ReaderConnection *m_connection;
    ReaderAction *m_action;
    osc::tagreset::Job m_job;
    QString m_errorCode;
    int m_process = 0; // status bar token
    bool m_running = false;
};

#endif // TAGRESET_H
