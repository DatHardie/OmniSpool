#ifndef MFCRESETJOB_H
#define MFCRESETJOB_H

#include <OscMfcReset.h>

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QObject>

class ReaderConnection;

// Sets MIFARE Classic sectors to transport state
// The steps come from osc::mfcreset::Job
class MfcResetJob : public QObject
{
    Q_OBJECT

public:
    // How a sector trailer reaches transport state
    using TrailerWrite = osc::mfcreset::TrailerWrite;
    struct Request
    {
        QString uid;
        int tagBlocks = 0;
        QList<QList<QByteArray>> keysA; // per sector, tried in order
        QList<QList<QByteArray>> keysB; // per sector, may be empty
        QList<TrailerWrite> trailers;   // per sector; empty: all KeyA
    };

    explicit MfcResetJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const Request &request, QString *error);
    bool isRunning() const { return m_running; }

signals:
    void progress(int done, int total);
    void finished(bool ok, const QString &error);

private:
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    bool send(const osc::JobNext &next);
    void proceed(const osc::JobNext &next);

    ReaderConnection *m_connection;
    osc::mfcreset::Job m_job;
    int m_process = 0; // status bar token
    int m_step = 0;
    bool m_running = false;
    bool m_answered = false;
};

#endif // MFCRESETJOB_H
