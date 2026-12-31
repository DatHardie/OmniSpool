#ifndef COMMANDSEQUENCE_H
#define COMMANDSEQUENCE_H

#include <OscSequence.h>

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QStringList>

class ProcessBar;
class ReaderConnection;

// Runs reader commands, stops at first failure
// The steps come from osc::Sequence
class CommandSequence : public QObject
{
    Q_OBJECT

public:
    struct Step
    {
        QJsonObject command;
        QString expect; // expected reply "data" in hex, empty: any
        int timeoutMs = 0;
        QString text; // status bar step
        QStringList uids; // allowed reply "uid", empty: any
        int back = -1; // see osc::Step
    };

    explicit CommandSequence(ReaderConnection *connection, QObject *parent = nullptr);

    // bar: the caller's; null: an own one
    bool start(const QString &description, const QList<Step> &steps, ProcessBar *bar = nullptr);
    bool isRunning() const { return m_running; }
    // After a failure: step, reader code
    int failedStep() const { return m_failedStep; }
    QString errorCode() const { return m_errorCode; }

signals:
    void finished(bool ok, const QString &error);

private:
    bool send(const osc::JobNext &next);
    void proceed(const osc::JobNext &next);
    void end();
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);

    ReaderConnection *m_connection;
    ProcessBar *m_ownBar;
    ProcessBar *m_bar = nullptr;
    QString m_description;
    QList<Step> m_steps; // commands as given
    osc::Sequence m_sequence;
    bool m_running = false;
    int m_failedStep = -1;
    QString m_errorCode;
    int m_sent = 0;
    bool m_answered = false;
};

// Steps of OmniSpoolCore and back
osc::Step toCore(const CommandSequence::Step &step);
CommandSequence::Step fromCore(const osc::Step &step);
std::vector<osc::Step> toCore(const QList<CommandSequence::Step> &steps);
QList<CommandSequence::Step> fromCore(const std::vector<osc::Step> &steps);

#endif // COMMANDSEQUENCE_H
