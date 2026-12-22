#ifndef MFCNDEFJOB_H
#define MFCNDEFJOB_H

#include "mfc.h"

#include <OscMfcNdef.h>

#include <QJsonObject>
#include <QList>
#include <QObject>

class ReaderConnection;

// NDEF on MIFARE Classic via mfcread/mfcwrite
// The steps come from osc::mfcndef::Job
class MfcNdefJob : public QObject
{
    Q_OBJECT

public:
    using Kind = osc::mfcndef::Kind;

    struct Request
    {
        Kind kind = Kind::Read;
        QString uid;
        int tagBlocks = 0;
        QByteArray message;                 // Write
        mfc::Protection protection = mfc::Protection::None;
        bool keepProtection = false;        // Write: protection as found
        QByteArray newKeyB;                 // Password
        QList<QByteArray> keyBCandidates;   // current key B, tried in order
    };

    explicit MfcNdefJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const Request &request, QString *error);
    bool start(const osc::mfcndef::Request &request, QString *error);
    bool isRunning() const { return m_running; }
    const osc::mfcndef::Outcome &outcome() const { return m_job.outcome(); }
    // After Read, Write: protection of the NDEF sectors
    bool protectionKnown() const { return outcome().protectionKnown; }
    mfc::Protection protection() const { return outcome().protection; }
    // MAD sectors that kept their own key B
    QList<int> keptMadSectors() const { return {outcome().keptMad.begin(), outcome().keptMad.end()}; }
    // A permanent lock began, then stopped
    bool lockIncomplete() const { return outcome().lockIncomplete; }
    // After a failure; write_failed: something was sent
    QString errorCode() const { return QString::fromStdString(outcome().code); }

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
    osc::mfcndef::Job m_job;
    Kind m_kind = Kind::Read;
    int m_process = 0; // status bar token
    int m_step = 0;
    bool m_running = false;
    bool m_answered = false;
};

#endif // MFCNDEFJOB_H
