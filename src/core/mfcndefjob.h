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
        bool keepProtection = false;        // Write: protection as found
        QByteArray newKeyB;                 // Password
        QList<QByteArray> keyBCandidates;   // current key B, tried in order
    };

    explicit MfcNdefJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const Request &request, QString *error);
    bool isRunning() const { return m_state != State::Idle; }
    // After Read, Write: protection of the NDEF sectors
    bool protectionKnown() const { return m_protectionKnown; }
    mfc::Protection protection() const { return m_protection; }
    // MAD sectors that kept their own key B
    const QList<int> &keptMadSectors() const { return m_keptMad; }
    // A permanent lock began, then stopped
    bool lockIncomplete() const { return m_lockIncomplete; }
    // After a failure; write_failed: something was sent
    const QString &errorCode() const { return m_errorCode; }

signals:
    void logMessage(const QString &text);
    // Read: message is the NDEF message
    void finished(bool ok, const QString &error, const QByteArray &message);

private:
    enum class State {
        Idle, ReadMad, ReadMad2, CheckBlank, CheckFormatted, ReadNdef, CheckLock, FindKeyB, Write
    };
    struct Key
    {
        QByteArray key;
        bool b = false;
        bool operator==(const Key &o) const { return b == o.b && key == o.key; }
    };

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
    void onBlankAuthFailed();
    void checkFormatted(int sector, const QByteArray &trailer);
    void nextBlankRange();
    void failNotBlank(int sector);
    void checkWritable(const QByteArray &trailer);
    // Every key B before the first write
    void findKeysB(const QList<int> &sectors);
    void tryNextKeyB();
    void onKeyB(bool accepted, const QByteArray &trailer);
    void keysFound();
    void splitAtBlankSectors();
    void startWrites(const QList<Key> &keys);
    void startLock();
    void writeNext();
    void onWriteAuthFailed(int block);
    void writeFailed(const QString &error);
    void failSectorKey(int sector);
    // No code: the one of the reader
    void fail(const QString &error, const QString &code = {});
    void succeed(const QByteArray &message = {});
    QString description() const;

    ReaderConnection *m_connection;
    int m_process = 0; // status bar token
    Request m_request;
    QString m_replyCode; // last error of the reader
    QString m_errorCode;
    bool m_written = false; // a write was sent
    State m_state = State::Idle;
    mfc::Layout m_layout;
    QByteArray m_mad1;
    QByteArray m_mad2;
    QList<Range> m_ranges;
    int m_range = 0;
    QByteArray m_area;
    QList<QByteArray> m_candidates;
    int m_candidate = 0;
    QList<int> m_keySectors; // sectors whose key B is needed
    int m_keySector = 0;
    QByteArray m_firstKey;    // key B of the first of them
    QByteArray m_passwordKey; // first one that is no transport key
    QList<mfc::Write> m_writes;
    int m_write = 0;
    QList<Key> m_keys;
    int m_key = 0;
    int m_tried = 0;        // keys refused by the current sector
    QList<int> m_formatted; // no MAD, but these are formatted
    bool m_locking = false; // second pass: final trailers
    bool m_lockIncomplete = false;
    QList<int> m_keptMad;
    bool m_protectionKnown = false;
    mfc::Protection m_protection = mfc::Protection::None;
    int m_step = 0;
    bool m_answered = false;
};

#endif // MFCNDEFJOB_H
