#ifndef FIRMWARESENDER_H
#define FIRMWARESENDER_H

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>

class ReaderConnection;
class ReaderInfo;

// New firmware to the running reader, which writes it itself (fwupdate)
class FirmwareSender : public QObject
{
    Q_OBJECT

public:
    explicit FirmwareSender(ReaderConnection *connection, QObject *parent = nullptr);

    static bool canSend(const ReaderInfo &info);
    // Without boot loader and partition table; empty and error if none
    static QByteArray updatePart(const QString &mcuId, const QByteArray &image, QString *error = nullptr);

    bool start(const QByteArray &firmware);
    void cancel(); // finished(false) follows
    bool isRunning() const { return m_step != Step::Idle; }
    // All of it was sent, the last reply got lost
    bool isUnsure() const { return m_unsure; }
    // Its partitions are too small for this firmware
    bool hasNoRoom() const { return m_noRoom; }
    // Why the reader did not load a firmware itself
    static QString loadError(const QJsonObject &reply);
    // Until the reader gives up by itself, tests shorten it
    void setGiveUpTime(int ms) { m_giveUpMs = ms; }

signals:
    void progress(int percent);
    void finished(bool ok, const QString &error); // ok: the reader restarts

private:
    enum class Step { Idle, Start, Data, Stop, Wait };

    void send(Step step);
    void sendAgain(const QString &error);
    void onReply(const QJsonObject &reply);
    void onNoReply();
    void stop(const QString &error);
    void finish(bool ok, const QString &error);

    ReaderConnection *m_connection;
    QTimer m_wait;
    Step m_step = Step::Idle;
    QByteArray m_firmware;
    qsizetype m_offset = 0;
    qsizetype m_block = 0;
    int m_tries = 0; // of the same line
    int m_giveUpMs = 11000;
    bool m_fast = false;
    bool m_cancelled = false;
    bool m_unsure = false;
    bool m_noRoom = false;
    QString m_error; // the first one of a line
};

#endif // FIRMWARESENDER_H
