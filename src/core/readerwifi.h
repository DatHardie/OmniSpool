#ifndef READERWIFI_H
#define READERWIFI_H

#include <OscAccess.h>

#include <QObject>
#include <QString>

class QJsonObject;
class ReaderConnection;
class ReaderInfo;

// Network of a reader, its password there, firmware from the web
class ReaderWifi : public QObject
{
    Q_OBJECT

public:
    struct Network
    {
        QString ssid;    // stored, empty: none
        QString address; // empty: not joined now
        QString name;    // for NetworkReader::portOf
        bool isProtected = false; // apps in the network need a password
    };

    explicit ReaderWifi(ReaderConnection *connection, QObject *parent = nullptr);

    static bool isSupported(const ReaderInfo &info);
    // The others only over USB, or set on its screen
    static bool canJoin(const ReaderInfo &info);
    static bool canProtect(const ReaderInfo &info);
    static bool canLoadFirmware(const ReaderInfo &info);
    // Why !canJoin(); port: as in ReaderConnection::open
    static QString joinRefusal(const ReaderInfo &info, const QString &port);
    // Empty: may be tried
    static QString entryError(const QString &ssid, const QString &password);
    // Of a firmware file; empty address: the latest release
    static QString addressError(const QString &address);

    // Exactly one signal answers each; false: not started
    bool askNetwork();
    bool join(const QString &ssid, const QString &password);
    bool forget();
    bool protect(const QString &password); // see NetworkLink::passwordError
    bool unprotect();
    bool lookForFirmware(const QString &address = {});
    // failed("cancelled") follows
    void cancel();
    bool isRunning() const { return !m_command.isEmpty(); }

signals:
    void network(const ReaderWifi::Network &network);
    void firmwareFound(int version, qint64 bytes); // 0: not told
    void failed(const QString &code, const QString &text);

private:
    bool send(const QString &description, QJsonObject command, int timeoutMs);
    void onReply(const QJsonObject &reply);
    void fail(const QString &code, const QString &text);

    ReaderConnection *m_connection;
    QString m_command; // running one
    int m_run = 0;     // drops a key that comes too late
    osc::access::Access m_access; // on its way to the reader
};

#endif // READERWIFI_H
