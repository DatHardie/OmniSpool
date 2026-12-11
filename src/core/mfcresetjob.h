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
    struct Request
    {
        QString uid;
        int tagBlocks = 0;
        QList<QList<QByteArray>> keysA; // per sector, tried in order
        QList<QList<QByteArray>> keysB; // per sector, may be empty
    };

    explicit MfcResetJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const Request &request, QString *error);
    bool isRunning() const { return m_state != State::Idle; }

signals:
    void progress(int done, int total);
    void finished(bool ok, const QString &error);

private:
    enum class State { Idle, Trailer, Bits, Unlock, Data, Check };

    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    bool send(State state, const QJsonObject &command);
    QString stepText(State state) const;
    bool write(State state, int block, const QByteArray &data, const QByteArray &key,
               bool keyB = false);
    bool writeTrailer();
    void writeData();
    void tryKeyB();
    void proceed(bool sent);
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
};

#endif // MFCRESETJOB_H
