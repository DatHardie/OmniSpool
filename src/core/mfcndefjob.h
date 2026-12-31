#ifndef MFCNDEFJOB_H
#define MFCNDEFJOB_H

#include <OscMfcNdef.h>

#include <QJsonObject>
#include <QList>
#include <QObject>

class ProcessBar;
class ReaderConnection;

// NDEF on MIFARE Classic via mfcread/mfcwrite
// The steps come from osc::mfcndef::Job
class MfcNdefJob : public QObject
{
    Q_OBJECT

public:
    using Kind = osc::mfcndef::Kind;

    explicit MfcNdefJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const osc::mfcndef::Request &request, QString *error);
    bool isRunning() const { return m_running; }
    const osc::mfcndef::Outcome &outcome() const { return m_job.outcome(); }

signals:
    void logMessage(const QString &text);
    // Read: message is the NDEF message
    void finished(bool ok, const QString &error, const QByteArray &message);

private:
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    bool send(const osc::JobNext &next);
    void proceed(const osc::JobNext &next);
    QString description() const;

    ReaderConnection *m_connection;
    ProcessBar *m_bar;
    osc::mfcndef::Job m_job;
    Kind m_kind = Kind::Read;
    int m_process = 0; // status bar token
    int m_step = 0;
    bool m_running = false;
    bool m_answered = false;
};

#endif // MFCNDEFJOB_H
