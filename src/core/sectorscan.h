#ifndef SECTORSCAN_H
#define SECTORSCAN_H

#include <QJsonObject>
#include <QObject>

class ReaderAction;
class ReaderConnection;

// Sector scan; protocol 8 tries Bambu keys first
class SectorScan : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        QJsonObject response; // the reader's scan reply
        bool keysSent = false;
        QString code;    // error code, empty on success
        QString message; // reader's error text
    };

    explicit SectorScan(ReaderConnection *connection, QObject *parent = nullptr);
    // false: not started, the connection logged why
    bool start();
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    // error empty: already logged by the connection
    void finished(bool ok, const QString &error);

private:
    void onSelected(const QJsonObject &response);
    void onScanned(const QJsonObject &response);
    bool sendScan(const QString &keys);
    void fail(const QJsonObject &response);

    ReaderConnection *m_connection;
    ReaderAction *m_select;
    ReaderAction *m_scan;
    Result m_result;
    bool m_running = false;
};

#endif // SECTORSCAN_H
