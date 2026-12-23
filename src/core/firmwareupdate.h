#ifndef FIRMWAREUPDATE_H
#define FIRMWAREUPDATE_H

#include "firmwareflasher.h"
#include "frontend.h"

#include <QJsonObject>
#include <QObject>
#include <QPair>
#include <QStringList>

class ReaderConnection;
class ReaderInfo;

// Flashing: checks, question, write, reconnect, version check
class FirmwareUpdate : public QObject
{
    Q_OBJECT

public:
    struct Request
    {
        QString mcu;     // hw::Mcu id
        QString mcuName; // shown in the question
        QString port;    // may be empty for UF2
        FirmwareFlasher::Firmware firmware;
        bool confirmed = false; // the caller asked already
    };
    struct Result
    {
        QString code;    // empty on success; version_mismatch may follow finished()
        QString message; // last logged text
        QString port;    // after the flash
        bool reopened = false;
        int readerFw = -1; // first identification after the flash
    };
    // Shipped firmware for a connected reader
    struct Offer
    {
        QString board;       // hw::Mcu id, empty: not known
        bool unsure = false; // other boards report the same chip
        FirmwareFlasher::Firmware shipped;
        bool newer = false;
        bool required = false; // reader's protocol is too old
        bool missing = false;  // too old, nothing shipped
    };

    // asker may be null for confirmed requests
    FirmwareUpdate(ReaderConnection *connection, Asker *asker, QObject *parent = nullptr);

    FirmwareFlasher *flasher() const { return m_flasher; }
    // Boards that fit the reader on this port
    static QStringList boards(const ReaderInfo &info, const QString &port);
    // preferred: used if several or none are reported
    static Offer check(const ReaderInfo &info, const QStringList &boards, const QString &preferred = {});
    static QString offerText(const ReaderInfo &info, const Offer &offer);
    // Code, text: reader's board forbids mcu; empty mcu: any
    static QPair<QString, QString> boardRefusal(const ReaderInfo &info, const QString &mcu);
    static QString question(const Request &request);
    // Boot drive boards: the desktop may open it
    static QString driveNote(const QString &mcu);
    // Nothing to flash: names the missing files
    static QString noFirmware(const QString &mcu, const QString &mcuName);
    // Reader runs another board's image (hw::boardImage)
    static QString wrongBoard(const QString &readerImage, const QString &mcu);
    // Reader's board unknown or not fitting
    static QString unknownBoard(const QString &readerBoard);
    // Port and flashing tool present; logs what is missing
    bool canStart(const QString &mcu, const QString &port);
    // false: nothing started, see result()
    bool start(const Request &request);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void status(const QString &text);
    void portChanged(const QString &port);
    void finished(bool ok);

private:
    void run();
    void onFlashed(bool ok, const QString &error);
    void onReaderReady(const QJsonObject &message);
    void say(const QString &text);
    void fail(const QString &code, const QString &message);
    // boardRefusal of the connected reader, nothing written
    QPair<QString, QString> flashRefusal(const QString &mcu) const;

    ReaderConnection *m_connection;
    Asker *m_asker;
    FirmwareFlasher *m_flasher;
    Request m_request;
    Result m_result;
    QString m_program; // flashing tool, empty for UF2
    int m_process = 0; // status bar token
    bool m_running = false;
    bool m_checkPending = false;
    int m_run = 0; // drops reminders of earlier runs
};

#endif // FIRMWAREUPDATE_H
