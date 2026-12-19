#ifndef READERCONNECTION_H
#define READERCONNECTION_H

#include "processtracker.h"
#include "readerinfo.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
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
    // Translated text for common codes, else the reader's
    static QString errorText(const QJsonObject &message);
    // Before "ready" or the ping reply
    static QString notIdentifiedMessage();
    // Why tag commands cannot run; empty: ready
    QString notReadyMessage() const;

    bool openSerial(const QString &portName, QString *errorText = nullptr);
    void attachDevice(QIODevice *device);
    void close();

    bool isOpen() const;
    bool isBusy() const;
    QString currentAction() const;
    // Also between two commands of a task
    bool isTaskRunning() const;
    // Opened, identification not asked yet
    bool isGreetingDue() const;
    QString runningTask() const;
    // Long tasks of all tabs, for the status bar
    ProcessTracker *processes();
    void setTimeout(int milliseconds);
    int timeout() const { return m_timeoutMs; }
    // Ping unless "ready" arrives within delayMs
    void scheduleGreeting(int delayMs = GreetingDelayMs, int timeoutMs = GreetingTimeoutMs);
    // Ping again once idle, e.g. after cfgset
    void refreshIdentity();

    // quietErrors: codes the caller reports itself
    bool startAction(const QString &actionId, const QString &description,
                     const QJsonObject &command, int timeoutMs = 0,
                     const QStringList &quietErrors = {});
    bool sendRaw(const QByteArray &line);
    // The next select must find it; empty: any
    void setExpectedUid(const QString &uid) { m_expectedUid = uid; }
    // How long select waits; 0: reader default
    void setTagWait(int milliseconds) { m_tagWaitMs = milliseconds; }

signals:
    void connectionChanged(bool open);
    void readerReady(const QJsonObject &info);
    void busyChanged(bool busy);
    void messageReceived(const QJsonObject &message);
    void actionFinished(const QString &actionId, const QJsonObject &response);
    // No reply in time; actionFinished does not follow
    void timedOut(const QString &actionId);
    void lineReceived(const QByteArray &line);
    void lineSent(const QByteArray &line);
    void logMessage(const QString &text);
    // Unsolicited "event" message, never a reply
    void readerEvent(const QJsonObject &event);

private:
    // One caller action as several reader commands
    struct Split
    {
        enum Kind { None, Write, MfcRead, NtagRead, BambuRead, Find };
        Kind kind = None;
        QString cmd;                // name the caller sent
        QJsonObject command;        // caller's command
        QList<QJsonObject> pending; // next commands
        QJsonObject base;           // first reply
        QByteArray data;            // collected bytes
        QJsonArray blocks;          // bamburead blocks
        QString uid;
        int done = 0;
        int total = 0;
        int bytes = 0;
        int timeoutMs = 0;
        // Tag search with both air interfaces
        int findMs = 0; // 0: ISO 14443-A only
        QElapsedTimer findTime;
        QJsonObject nfcV; // reply for the tag found
    };

    ProcessTracker m_processes;
    bool planSplit(const QJsonObject &command, Split *split, QString *error) const;
    bool sendRequest(const QJsonObject &command, int timeoutMs);
    void beginAction(const QString &actionId, const QString &description,
                     const QStringList &quietErrors);
    void onSplitReply(QJsonObject message);
    // true: "select" answered, false: next request sent
    bool findTag(QJsonObject *message);
    QJsonObject findRequest(QLatin1StringView cmd) const;
    void finishSplit(QJsonObject response);
    QJsonObject localKdf(const QJsonObject &command) const;
    void onReadyRead();
    void onSerialError(QSerialPort::SerialPortError error);
    void onTimeout();
    void onRestart();
    void sendGreeting();
    void processLine(const QByteArray &line);
    void writeLine(const QByteArray &line);
    void finishAction();
    void onReaderIdentified(const QJsonObject &message);
    void startSubscription();
    bool isReplyToAction(const QJsonObject &message) const;
    bool isOtherTag(const QJsonObject &message);
    // Reply for a tag other than expected
    QJsonObject otherTag(const QJsonObject &found) const;
    static bool isResponse(const QJsonObject &message);

    QPointer<QIODevice> m_device;
    QSerialPort *m_serial = nullptr;
    QByteArray m_buffer;
    bool m_discardLine = false;
    QTimer m_timer;
    QTimer m_greetingTimer;
    int m_timeoutMs = 120000; // Bambu scan may exceed 60 s
    int m_greetingTimeoutMs = GreetingTimeoutMs;
    bool m_greetingRetried = false;
    QString m_actionId;
    QString m_actionDescription;
    QStringList m_actionQuietErrors;
    qint64 m_actionRequestId = 0;
    QString m_sentCommand; // last request, also of a split
    QString m_expectedUid;
    int m_tagWaitMs = 0;
    int m_nextRequestId = 1;
    ReaderInfo m_info;
    bool m_subscribePending = false;
    bool m_identifyPending = false;
    Split m_split;
};

#endif // READERCONNECTION_H
