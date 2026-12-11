#ifndef READERCONNECTION_H
#define READERCONNECTION_H

#include "processtracker.h"
#include "readerinfo.h"

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSerialPort>
#include <QTimer>

class QIODevice;

// Zeilen-JSON-Protokoll zum Reader, unabhaengig vom Transport
class ReaderConnection : public QObject
{
    Q_OBJECT

public:
    static constexpr int GreetingDelayMs = 1500;
    static constexpr int GreetingTimeoutMs = 3000;
    // Longest accepted reply line (PROTOCOL.md)
    static constexpr qsizetype MaxReplyBytes = 1024 * 1024;

    explicit ReaderConnection(QObject *parent = nullptr);

    // Capabilities of the connected reader
    ReaderInfo readerInfo() const;
    // Error code of an "error" reply, empty if none
    static QString errorCode(const QJsonObject &message);
    // Before "ready" or the ping reply
    static QString notIdentifiedMessage();

    bool openSerial(const QString &portName, QString *errorText = nullptr);
    void attachDevice(QIODevice *device);
    void close();

    bool isOpen() const;
    bool isBusy() const;
    QString currentAction() const;
    // Long tasks of all tabs, for the status bar
    ProcessTracker *processes();
    void setTimeout(int milliseconds);
    // Ping unless "ready" arrives within delayMs
    void scheduleGreeting(int delayMs = GreetingDelayMs, int timeoutMs = GreetingTimeoutMs);

    // quietErrors: codes the caller reports itself
    bool startAction(const QString &actionId, const QString &description,
                     const QJsonObject &command, int timeoutMs = 0,
                     const QStringList &quietErrors = {});
    bool sendRaw(const QByteArray &line);

signals:
    void connectionChanged(bool open);
    void readerReady(const QJsonObject &info);
    void busyChanged(bool busy);
    void messageReceived(const QJsonObject &message);
    void actionFinished(const QString &actionId, const QJsonObject &response);
    void lineReceived(const QByteArray &line);
    void lineSent(const QByteArray &line);
    void logMessage(const QString &text);
    // Unsolicited "event" message, never a reply
    void readerEvent(const QJsonObject &event);

private:
    ProcessTracker m_processes;
    void onReadyRead();
    void onSerialError(QSerialPort::SerialPortError error);
    void onTimeout();
    void sendGreeting();
    void processLine(const QByteArray &line);
    void writeLine(const QByteArray &line);
    void finishAction();
    void onReaderIdentified(const QJsonObject &message);
    void startSubscription();
    bool isReplyToAction(const QJsonObject &message) const;
    static bool isResponse(const QJsonObject &message);

    QPointer<QIODevice> m_device;
    QSerialPort *m_serial = nullptr;
    QByteArray m_buffer;
    bool m_discardLine = false;
    QTimer m_timer;
    QTimer m_greetingTimer;
    int m_timeoutMs = 120000; // Bambu scan may exceed 60 s
    int m_greetingTimeoutMs = GreetingTimeoutMs;
    QString m_actionId;
    QString m_actionDescription;
    QStringList m_actionQuietErrors;
    qint64 m_actionRequestId = 0;
    int m_nextRequestId = 1;
    ReaderInfo m_info;
    bool m_subscribePending = false;
};

#endif // READERCONNECTION_H
