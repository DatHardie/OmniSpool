#ifndef TYPE5WRITE_H
#define TYPE5WRITE_H

#include "frontend.h"
#include "tagidentity.h"

#include <OscType5Flow.h>

#include <QByteArray>
#include <QObject>

class ReaderAction;
class ReaderConnection;
class WriteGate;

// Writes one NFC-V block, reads it back
// The steps come from osc::type5::WriteFlow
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
    // Typed block content; empty: invalid
    static QByteArray typedData(const QString &text);
    // false: a character it never takes
    static bool mayBecomeData(const QString &text);
    // false: not started, see result()
    bool start(int block, const QByteArray &data);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void hint(const Hint &hint);
    void finished(bool ok);

private:
    void proceed(const osc::FlowNext &next);

    ReaderConnection *m_connection;
    Asker *m_asker;
    WriteGate *m_gate;
    ReaderAction *m_action;
    osc::type5::WriteFlow m_flow;
    Result m_result;
    bool m_running = false;
};

#endif // TYPE5WRITE_H
