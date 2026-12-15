#ifndef SECTORSCAN_H
#define SECTORSCAN_H

#include "tagidentity.h"

#include <QJsonObject>
#include <QObject>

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

    explicit SectorScan(ReaderConnection *connection, QObject *parent = nullptr);
    // false: not started, the gate logged why
    bool start();
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    // error empty: already logged by the connection
    void finished(bool ok, const QString &error);

private:
    void onCleared();
    void onScanned(const QJsonObject &response);
    bool sendScan(const QString &keys);
    void fail(const QJsonObject &response);

    ReaderConnection *m_connection;
    WriteGate *m_gate;
    ReaderAction *m_scan;
    Result m_result;
    bool m_running = false;
};

#endif // SECTORSCAN_H
