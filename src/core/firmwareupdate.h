#ifndef FIRMWAREUPDATE_H
#define FIRMWAREUPDATE_H

#include "firmwareflasher.h"
#include "frontend.h"

#include <QJsonObject>
#include <QObject>
#include <QPair>
#include <QStringList>
#include <QTimer>

class FirmwareSender;
class ReaderConnection;
class ReaderInfo;

// Flashing: checks, question, write, reconnect, version check
// No boot loader: the running firmware takes it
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
        bool takesIt = false;   // the running firmware can update itself
        // The reader loads it: only firmware.fw, 0: untold
        bool overWifi = false;
        QString address; // of the file, empty: the latest release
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
        bool required = false; // reader's protocol is older: ask now
        bool missing = false;  // older protocol, nothing shipped
    };

    // asker may be null for confirmed requests
    FirmwareUpdate(ReaderConnection *connection, Asker *asker, QObject *parent = nullptr);
    // Logs every flash tool line, for a terminal
    void setVerbose(bool verbose) { m_verbose = verbose; }

    FirmwareFlasher *flasher() const { return m_flasher; }
    // Boards that fit the reader on this port
    static QStringList boards(const ReaderInfo &info, const QString &port);
    // preferred: used if several or none are reported
    static Offer check(const ReaderInfo &info, const QStringList &boards, const QString &preferred = {});
    static QString offerText(const ReaderInfo &info, const Offer &offer);
    // Question of a required offer
    static QString requiredText(const ReaderInfo &info, const Offer &offer, const QString &mcuName);
    // Code, text: the reader's board forbids mcu
    static QPair<QString, QString> boardRefusal(const ReaderInfo &info, const QString &mcu);
    static QString question(const Request &request);
    // Question firmware-flash, text from question()
    static Question flashQuestion(const Request &request);
    // Flashing over USB was stopped
    static QString cancelledText();
    // Boot drive boards: the desktop may open it
    static QString driveNote(const QString &mcu);
    // Nothing to flash: names the missing files
    // files: with what a build lacks
    static QString noFirmware(const QString &mcu, const QString &mcuName, bool files = false);
    // The reader lacks fwload
    static QString noWifiUpdateText();
    // Reader runs another board's image (hw::boardImage)
    static QString wrongBoard(const QString &readerImage, const QString &mcu);
    // Reader's board unknown or not fitting
    static QString unknownBoard(const QString &readerBoard);
    // Port and flash tool present; logs what lacks
    bool canStart(const QString &mcu, const QString &port);
    // false: nothing started, see result()
    bool start(const Request &request);
    bool isRunning() const { return m_running; }
    // Ends the tool, the wait or the transfer
    void cancel();
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void status(const QString &text);
    void portChanged(const QString &port);
    void progress(int percent);
    void runningChanged(bool running);
    void finished(bool ok);

private:
    // Update by the running firmware
    enum class Taking { No, Asking, Sending, Loading, Restarting, Confirming };

    static QString noEsptoolText();
    void run();
    void setRunning(bool running);
    void askReader(const QString &error);
    void sendFirmware();
    void onSent(bool ok, const QString &error);
    void loadOverWifi();
    void onLoaded(const QJsonObject &reply);
    void loadFailed(const QString &code, const QString &text);
    void onTakingTimer();
    void endRestart(const QString &message);
    void endTaking(const QString &error, const QString &advice = {});
    void onFlashed(bool ok, const QString &error);
    void flashFailed(const QString &error);
    void onReaderReady(const QJsonObject &message);
    void say(const QString &text);
    void fail(const QString &code, const QString &message);
    // boardRefusal of the connected reader, nothing written
    QPair<QString, QString> flashRefusal(const QString &mcu) const;

    bool m_verbose = false;
    QStringList m_toolLines; // logged after a failure
    ReaderConnection *m_connection;
    Asker *m_asker;
    FirmwareFlasher *m_flasher;
    FirmwareSender *m_sender;
    Request m_request;
    Result m_result;
    QString m_program; // flashing tool, empty for UF2
    int m_process = 0; // status bar token
    bool m_running = false;
    bool m_checkPending = false;
    int m_run = 0; // drops reminders of earlier runs
    Taking m_taking = Taking::No;
    QTimer m_takingTimer;
    int m_reopenTries = 0;
    bool m_cancelled = false;
    int m_before = 0; // firmware at the start, if it runs on
    bool m_unsure = false; // the last reply got lost
    bool m_replyLost = false; // of a loading reader, not decided yet
    bool m_written = false;  // the tool has changed the flash
    QString m_flashError;    // of the tool
};

#endif // FIRMWAREUPDATE_H
