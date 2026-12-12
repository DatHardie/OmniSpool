#ifndef MFCRESETJOB_H
#define MFCRESETJOB_H

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QObject>

class ReaderConnection;

// Sets MIFARE Classic sectors to transport state
class MfcResetJob : public QObject
{
    Q_OBJECT

public:
    // How a sector trailer reaches transport state
    enum class TrailerWrite {
        KeyA,         // one write with key A
        KeyB,         // one write with key B
        KeyBThenKeyA, // key B sets the bits, key A the keys
        Keep          // already transport, not written
    };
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
    bool isRunning() const { return m_state != State::Idle; }

signals:
    void progress(int done, int total);
    void finished(bool ok, const QString &error);

private:
    enum class State { Idle, Trailer, Bits, Unlock, Data, Check, Present };

    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    bool send(State state, const QJsonObject &command);
    QString stepText(State state) const;
    bool write(State state, int block, const QByteArray &data, const QByteArray &key,
               bool keyB = false);
    TrailerWrite trailerWrite() const;
    bool startSector();
    bool writeTrailer();
    bool writeKeyB();
    bool writeDataBlocks();
    void writeData();
    void tryKeyB();
    void proceed(bool sent);
    // Asks whether the tag is still there
    void failChecked(const QString &error);
    void fail(const QString &error);

    ReaderConnection *m_connection;
    int m_process = 0; // status bar token
    Request m_request;
    State m_state = State::Idle;
    int m_sector = 0;
    int m_keyA = 0;
    int m_keyB = 0;
    int m_step = 0;
    bool m_answered = false;
    QString m_pendingError; // shown if the tag is still there
};

#endif // MFCRESETJOB_H
