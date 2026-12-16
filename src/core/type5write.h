#ifndef TYPE5WRITE_H
#define TYPE5WRITE_H

#include "frontend.h"
#include "tagidentity.h"

#include <QByteArray>
#include <QJsonObject>
#include <QObject>

class ReaderAction;
class ReaderConnection;
class WriteGate;

// Writes one NFC-V block, reads it back
class Type5Write : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        tagid::Identity identity;
        QByteArray before; // block as found
        QString code;      // error code, empty on success
        QString message;
    };

    Type5Write(ReaderConnection *connection, Asker *asker, QObject *parent = nullptr);
    // false: not started, see result()
    bool start(int block, const QByteArray &data);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void hint(const Hint &hint);
    void finished(bool ok);

private:
    void onCleared();
    void write();
    void onReply(const QJsonObject &response);
    void fail(const QString &code, const QString &message);

    ReaderConnection *m_connection;
    Asker *m_asker;
    WriteGate *m_gate;
    ReaderAction *m_action;
    Result m_result;
    int m_block = 0;
    QByteArray m_data;
    bool m_running = false;
    bool m_verify = false; // reading back
};

#endif // TYPE5WRITE_H
