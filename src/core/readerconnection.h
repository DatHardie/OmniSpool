#ifndef READERCONNECTION_H
#define READERCONNECTION_H

#include "processtracker.h"
#include "readerinfo.h"

#include <OscSplitter.h>

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>

class NetworkLink;
class QIODevice;
class QTcpSocket;

// JSON lines to the reader, over any transport
class ReaderConnection : public QObject
{
    Q_OBJECT

public:
    static constexpr int GreetingDelayMs = 1500;
    static constexpr int GreetingTimeoutMs = 3000;
    // Longest accepted reply line (PROTOCOL.md)
    static constexpr qsizetype MaxReplyBytes = 1024 * 1024;

    explicit ReaderConnection(QObject *parent = nullptr);
    ~ReaderConnection() override;

    // Capabilities of the connected reader
    ReaderInfo readerInfo() const;
    // Code of an "error" reply, empty if none
    static QString errorCode(const QJsonObject &message);
    // Translated text for common codes, else the reader's
    static QString errorText(const QJsonObject &message);
    // errorText where the reader's text adds nothing
    static QString shownError(const QJsonObject &message);
    static QString noAnswerText();
    static QString lostText();
    static QString restartedText();
    static QString errorLine(const QJsonObject &message);
    // The line without passwords, to show it
    static QByteArray shownLine(const QByteArray &line);
    // Before "ready" or the ping reply
    static QString notIdentifiedMessage(bool flashHint = true);
    // Why tag commands cannot run; empty: ready
    QString notReadyMessage() const;
    static QString notConnectedMessage();
    // Serial ports a reader can be on
    static QList<QSerialPortInfo> usablePorts();
    //: %1 = port, %2 = reason
    static QString openFailedText(const QString &port, const QString &error);
    // Linux: how to get access; empty: has it
    static QString noAccessText(const QString &port);
    // Names the running task
    QString busyMessage() const;
    // Not open or busy; alsoTasks: between commands, too
    QString inUseMessage(bool alsoTasks = false) const;
    // Not open, busy or not ready; else empty
    QString blockedMessage(bool alsoTasks = false) const;

    // Serial port or network reader (NetworkReader::portOf)
    // Network: true at once, connectionChanged or openFailed follows
    bool open(const QString &port, QString *errorText = nullptr);
    bool isOpening() const; // in the network
    NetworkLink *network() { return m_network; }
    // Its name and address, for later without cable
    void rememberNetwork(const QJsonObject &message) const;
    void attachDevice(QIODevice *device);
    void close();

    bool isOpen() const;
    // It ended by itself; the reason was logged
    bool isLossTold() const { return m_lossTold; }
    bool isBusy() const;
    QString currentAction() const;
    // Also between two commands of a task
    bool isTaskRunning() const;
    // Not identified, another ping follows
    bool isGreetingDue() const;
    QString runningTask() const;
    // Long tasks of all tabs, for the status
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
    // The running command ends, no further one follows
    void stop() { m_stopped = true; }
    // Ends wifiset, fwcheck and fwload; their reply follows
    void interrupt();
    // The next select must find it; empty: any
    void setExpectedUid(const QString &uid) { m_expectedUid = uid; }
    // How long select waits; 0: reader default
    void setTagWait(int milliseconds) { m_tagWaitMs = milliseconds; }
    // During fwupdate; 0: as identified
    void setLineLimit(int characters) { m_lineLimit = characters; }
    void setBaudRate(int baud); // 0: the usual one

signals:
    void connectionChanged(bool open);
    // Only in the network
    void openFailed(const QString &text);
    void readerReady(const QJsonObject &info);
    void busyChanged(bool busy);
    void messageReceived(const QJsonObject &message);
    void actionFinished(const QString &actionId, const QJsonObject &response);
    // No reply in time; actionFinished does not follow
    void timedOut(const QString &actionId);
    // Both as shownLine()
    void lineReceived(const QByteArray &line);
    void lineSent(const QByteArray &line);
    void logMessage(const QString &text);
    // Unsolicited "event" message, never a reply
    void readerEvent(const QJsonObject &event);

private:
    ProcessTracker m_processes;
    bool sendRequest(const QJsonObject &command, int timeoutMs);
    void beginAction(const QString &actionId, const QString &description,
                     const QStringList &quietErrors);
    // Sends the next command or answers the caller
    void proceedSplit(const osc::Splitter::Next &next);
    void finishSplit(const QJsonObject &response);
    void onReadyRead();
    void dropUnsent();
    bool openSerial(const QString &portName, QString *errorText);
    void attachSocket(QTcpSocket *socket, const QByteArray &ready);
    void onSerialError(QSerialPort::SerialPortError error);
    void onTimeout();
    void onRestart();
    void sendGreeting();
    void processLine(const QByteArray &line);
    void checkBootFailure(const QByteArray &line);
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
    NetworkLink *m_network;
    QTcpSocket *m_socket = nullptr;
    QByteArray m_buffer;
    bool m_discardLine = false;
    bool m_stopped = false;
    bool m_lossTold = false;
    bool m_bootFailed = false; // told once, until the reader answers
    QTimer m_timer;
    QTimer m_greetingTimer;
    QTimer m_addressTimer;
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
    int m_lineLimit = 0;
    int m_nextRequestId = 1;
    ReaderInfo m_info;
    bool m_subscribePending = false;
    bool m_identifyPending = false;
    osc::Splitter m_splitter; // one caller action as several commands
    osc::Repeat m_repeat;     // of each of them
    QElapsedTimer m_splitClock;
    int m_splitTimeoutMs = 0;
    int m_finished = 0; // actions so far, tells old from new
};

#endif // READERCONNECTION_H
