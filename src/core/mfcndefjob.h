#ifndef MFCNDEFJOB_H
#define MFCNDEFJOB_H

#include "mfc.h"

#include <QJsonObject>
#include <QList>
#include <QObject>

class ReaderConnection;

// NDEF on MIFARE Classic via mfcread/mfcwrite
class MfcNdefJob : public QObject
{
    Q_OBJECT

public:
    enum class Kind { Read, Write, Protect };

    struct Request
    {
        Kind kind = Kind::Read;
        QString uid;
        int tagBlocks = 0;
        QByteArray message;                 // Write
        mfc::Protection protection = mfc::Protection::None;
        QByteArray newKeyB;                 // Password
        QList<QByteArray> keyBCandidates;   // current key B, tried in order
    };

    explicit MfcNdefJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const Request &request, QString *error);
    bool isRunning() const { return m_state != State::Idle; }
    // After Read: protection of the NDEF sectors
    bool protectionKnown() const { return m_protectionKnown; }
    mfc::Protection protection() const { return m_protection; }

signals:
    void logMessage(const QString &text);
    // Read: message is the NDEF message
    void finished(bool ok, const QString &error, const QByteArray &message);

private:
    enum class State { Idle, ReadMad, ReadMad2, CheckBlank, ReadNdef, CheckLock, FindKeyB, Write };

    struct Range
    {
        int block = 0;
        int count = 0;
    };

    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    bool send(State state, const QJsonObject &command);
    QString stepText(State state, const QJsonObject &command) const;
    bool read(State state, int block, int count, const QByteArray &key, bool keyB = false);
    void afterMad();
    void readNextRange();
    void checkBlank(int block, const QByteArray &data);
    void checkWritable(const QByteArray &trailer);
    void tryNextKeyB();
    void startWrites(const QList<QByteArray> &keys, bool keyB);
    void writeNext();
    void onWriteAuthFailed(int block);
    void fail(const QString &error);
    void succeed(const QByteArray &message = {});
    QString description() const;

    ReaderConnection *m_connection;
    int m_process = 0; // status bar token
    Request m_request;
    State m_state = State::Idle;
    mfc::Layout m_layout;
    QByteArray m_mad1;
    QByteArray m_mad2;
    QList<Range> m_ranges;
    int m_range = 0;
    QByteArray m_area;
    QList<QByteArray> m_candidates;
    int m_candidate = 0;
    QList<mfc::Write> m_writes;
    int m_write = 0;
    QList<QByteArray> m_keys;
    int m_key = 0;
    bool m_keyB = false;
    bool m_protectionKnown = false;
    mfc::Protection m_protection = mfc::Protection::None;
    int m_step = 0;
    bool m_answered = false;
};

#endif // MFCNDEFJOB_H
