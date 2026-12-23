#ifndef READERWIFI_H
#define READERWIFI_H

#include <QObject>
#include <QString>

class QJsonObject;
class ReaderConnection;
class ReaderInfo;

// Network of a reader without a screen, and what the latest release has
class ReaderWifi : public QObject
{
    Q_OBJECT

public:
    explicit ReaderWifi(ReaderConnection *connection, QObject *parent = nullptr);

    static bool isSupported(const ReaderInfo &info);
    // Empty: may be tried
    static QString entryError(const QString &ssid, const QString &password);

    // Exactly one signal answers each; false: not started
    bool askNetwork();
    bool join(const QString &ssid, const QString &password);
    bool forget();
    bool lookForFirmware();
    // failed("cancelled") follows
    void cancel();
    bool isRunning() const { return !m_command.isEmpty(); }

signals:
    void network(const QString &ssid, const QString &address); // empty: none, not joined now
    void firmwareFound(int version, qint64 bytes);
    void failed(const QString &code, const QString &text);

private:
    bool send(const QString &description, QJsonObject command, int timeoutMs);
    void onReply(const QJsonObject &reply);
    void fail(const QString &code, const QString &text);

    ReaderConnection *m_connection;
    QString m_command; // running one
};

#endif // READERWIFI_H
