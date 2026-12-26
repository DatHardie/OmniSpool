#ifndef SECTORSCAN_H
#define SECTORSCAN_H

#include "tagidentity.h"

#include <QJsonObject>
#include <QObject>

class Asker;
class ReaderAction;
class ReaderConnection;
class WriteGate;

// Sector scan: writes each first block back unchanged
class SectorScan : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        tagid::Identity identity;
        QJsonObject response; // the reader's scan reply
        bool keysSent = false;
        QString code;    // error code, empty on success
        QString message; // reader's error text
    };

    // asker: asked before the scan
    SectorScan(ReaderConnection *connection, Asker *asker, QObject *parent = nullptr);
    // false: not started, the gate logged why
    bool start();
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void finished(bool ok);

private:
    void onCleared();
    void scan();
    void onScanned(const QJsonObject &response);
    void fail(const QJsonObject &response);

    ReaderConnection *m_connection;
    Asker *m_asker;
    WriteGate *m_gate;
    ReaderAction *m_scan;
    Result m_result;
    bool m_running = false;
};

#endif // SECTORSCAN_H
