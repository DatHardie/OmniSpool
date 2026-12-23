#include "firmwareupdate.h"

#include "firmwaresender.h"
#include "hardware.h"
#include "networkreader.h"
#include "processtracker.h"
#include "protocol.h"
#include "readerconnection.h"
#include "readerinfo.h"
#include "readerwifi.h"

#include <QDir>
#include <QFile>
#include <QPointer>
#include <QScopeGuard>
#include <QSerialPortInfo>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace {
constexpr int IdentifyMs = ReaderConnection::GreetingDelayMs + ReaderConnection::GreetingTimeoutMs + 500;
constexpr int RestartMs = 15000;
constexpr int RejoinMs = 60000; // until it is back in the network
constexpr int ConfirmMs = 3000;
constexpr int SilentMs = 8000; // the ESP8266 copies the firmware first
constexpr int ReopenMs = 500; // native USB: the port comes back
const auto LoadAction = "firmware_load"_L1;
}

FirmwareUpdate::FirmwareUpdate(ReaderConnection *connection, Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_asker(asker)
    , m_flasher(new FirmwareFlasher(this))
    , m_sender(new FirmwareSender(connection, this))
{
    connect(m_flasher, &FirmwareFlasher::step, this, [this](const QString &text) {
        m_connection->processes()->setStep(m_process, text);
    });
    connect(m_flasher, &FirmwareFlasher::progress, this, [this](int percent) {
        m_written = true;
        m_connection->processes()->progress(m_process, percent, 100);
        emit progress(percent);
    });
    connect(m_sender, &FirmwareSender::progress, this, [this](int percent) {
        m_connection->processes()->progress(m_process, percent, 100);
        emit progress(percent);
    });
    connect(m_sender, &FirmwareSender::finished, this, &FirmwareUpdate::onSent);
    connect(m_connection, &ReaderConnection::readerEvent, this, [this](const QJsonObject &event) {
        const qint64 total = event.value(proto::str(SP_KEY_TOTAL)).toInteger();
        if (m_taking != Taking::Loading || total <= 0)
            return;
        const int percent = int(event.value(proto::str(SP_KEY_DONE)).toInteger() * 100 / total);
        m_connection->processes()->progress(m_process, percent, 100);
        emit progress(percent);
    });
    connect(m_connection, &ReaderConnection::actionFinished, this, [this](const QString &id, const QJsonObject &reply) {
        if (id == LoadAction && m_taking == Taking::Loading)
            onLoaded(reply);
    });
    connect(m_connection, &ReaderConnection::timedOut, this, [this](const QString &id) {
        if (id == LoadAction && m_taking == Taking::Loading)
            loadFailed(u"no_answer"_s, tr("The reader does not answer."));
    });
    m_takingTimer.setSingleShot(true);
    connect(&m_takingTimer, &QTimer::timeout, this, &FirmwareUpdate::onTakingTimer);
    // Tool lines name their tool: "esptool: ..."
    connect(m_flasher, &FirmwareFlasher::outputLine, this, [this](const QString &line) {
        const FirmwareFlasher::Tool tool = FirmwareFlasher::tool(m_request.mcu);
        emit logMessage((tool == FirmwareFlasher::Tool::Uf2 ? u"UF2"_s : FirmwareFlasher::toolName(tool)) + u": "_s
                        + line);
    });
    connect(m_flasher, &FirmwareFlasher::finished, this, &FirmwareUpdate::onFlashed);
    connect(m_connection, &ReaderConnection::readerReady, this, &FirmwareUpdate::onReaderReady);
    // Another reader later is not the flashed one
    // It heard a command: it keeps the new firmware
    connect(m_connection, &ReaderConnection::busyChanged, this, [this](bool busy) {
        if (!busy && m_taking == Taking::Confirming)
            endRestart({});
    });
    connect(m_connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        if (open) {
            if (m_taking == Taking::Restarting)
                m_takingTimer.start(RestartMs); // it reports now
            return;
        }
        // Over Wi-Fi the restart can overtake the reply
        if (m_taking == Taking::Loading && NetworkReader::isPort(m_request.port)) {
            m_taking = Taking::Restarting;
            m_replyLost = m_unsure = m_checkPending = true;
        }
        if (m_taking == Taking::Restarting) {
            m_reopenTries = (NetworkReader::isPort(m_request.port) ? RejoinMs : RestartMs) / ReopenMs;
            m_takingTimer.start(ReopenMs);
        } else if (m_taking == Taking::Asking || m_taking == Taking::Confirming) {
            m_takingTimer.start(0);
        } else if (m_taking == Taking::Loading) {
            loadFailed(u"no_answer"_s, tr("The connection to the reader was lost."));
        } else {
            m_checkPending = false;
        }
    });
}

void FirmwareUpdate::setRunning(bool running)
{
    if (m_running == running)
        return;
    m_running = running;
    emit runningChanged(running);
}

void FirmwareUpdate::cancel()
{
    m_cancelled = true;
    if (m_taking == Taking::Sending)
        m_sender->cancel();
    else if (m_taking == Taking::Loading)
        m_connection->interrupt();
    else if (m_taking == Taking::Asking)
        endTaking(m_flashError);
    else if (m_taking == Taking::Restarting) {
        m_reopenTries = 0;
        onTakingTimer();
    } else
        m_flasher->cancel();
}

QString FirmwareUpdate::question(const Request &request)
{
    const FirmwareFlasher::Firmware &firmware = request.firmware;
    if (request.overWifi) {
        const QString file = firmware.fw > 0 ? tr("firmware v%1").arg(firmware.fw) : tr("firmware that tells no version");
        const QString source = request.address.isEmpty() ? tr("latest OmniSpool release") : request.address;
        //: %1 = firmware v42, %2 = board, %3 = release or address
        return tr("Install %1 on the %2 over Wi-Fi?\n\nSource: %3\nThe reader loads the file and restarts. Tags are not touched.")
            .arg(file, request.mcuName, source);
    }
    const QString what = firmware.fw > 0 ? tr("the OmniSpool firmware v%1 (protocol %2)")
                                               .arg(firmware.fw)
                                               .arg(firmware.proto)
                                         : QDir::toNativeSeparators(firmware.path);
    const QString prepare = request.takesIt ? QString() : FirmwareFlasher::preparation(request.mcu);
    const bool uf2 = FirmwareFlasher::isUf2(request.mcu);
    const QString port = NetworkReader::shownPort(request.port);
    QString text =
        uf2 && prepare.isEmpty() && !port.isEmpty()
            ? tr("Write %1 to the %2 on %3?\n\nThe board restarts into its boot loader and "
                 "the firmware is copied to its drive. If no drive appears, hold BOOTSEL "
                 "while plugging the board in. Tags are not touched.")
                  .arg(what, request.mcuName, port)
        : uf2 && prepare.isEmpty()
            ? tr("Write %1 to the %2?\n\nThe firmware is copied to the drive of its boot "
                 "loader: hold BOOTSEL while plugging the board in. Tags are not touched.")
                  .arg(what, request.mcuName)
        : uf2 && !port.isEmpty()
            ? tr("Write %1 to the %2 on %3?\n\nThe firmware is copied to the drive of the "
                 "board's boot loader. Tags are not touched.")
                  .arg(what, request.mcuName, port)
        : uf2 ? tr("Write %1 to the %2?\n\nThe firmware is copied to the drive of the "
                   "board's boot loader. Tags are not touched.")
                    .arg(what, request.mcuName)
        : port.isEmpty()
            ? tr("Write %1 to the %2?\n\nThe firmware on the controller is replaced. "
                 "Tags are not touched.")
                  .arg(what, request.mcuName)
            : tr("Write %1 to the %2 on %3?\n\nThe firmware on the controller is "
                 "replaced. Tags are not touched.")
                  .arg(what, request.mcuName, port);
    if (uf2)
        text += u"\n\n"_s + driveNote(request.mcu);
    // Image of one board: warn
    if (hw::boardInfo(request.mcu).flags & hw::BoardImage)
        //: %1 = board, e.g. ESP32-S3 (LCDWIKI ES3C40P)
        text += u"\n\n"_s + tr("This firmware is only for the %1; on another board it may drive "
                               "pins that are wired differently.")
                                .arg(request.mcuName);
    return prepare.isEmpty() ? text : text + u"\n\n"_s + prepare;
}

QString FirmwareUpdate::driveNote(const QString &mcu)
{
    if (!FirmwareFlasher::isUf2(mcu))
        return {};
    return tr("Your file manager may open a window for the boot loader drive; you can close it.");
}

void FirmwareUpdate::say(const QString &text)
{
    m_result.message = text;
    emit logMessage(text);
}

void FirmwareUpdate::fail(const QString &code, const QString &message)
{
    setRunning(false);
    m_result.code = code;
    if (!message.isEmpty())
        say(message);
    emit finished(false);
}

bool FirmwareUpdate::canStart(const QString &mcu, const QString &port)
{
    // Its board decides; wait for the identification
    if (m_connection->isGreetingDue()) {
        m_result.code = u"busy"_s;
        const QString text = tr("The reader has not identified itself yet; try again in a moment.");
        emit status(text);
        say(text);
        return false;
    }
    if (const auto [code, text] = flashRefusal(mcu); !code.isEmpty()) {
        m_result.code = code;
        emit status(text);
        say(text);
        return false;
    }
    // No cable, no boot loader
    if (NetworkReader::isPort(port)) {
        m_program.clear();
        if (FirmwareSender::canSend(m_connection->readerInfo()))
            return true;
        const bool open = m_connection->isOpen();
        m_result.code = open ? u"not_supported"_s : u"not_connected"_s;
        const QString text = open ? tr("The firmware of this reader takes no update over Wi-Fi; connect it over USB.")
                                  : tr("Connect to the reader first.");
        emit status(text);
        say(text);
        return false;
    }
    const FirmwareFlasher::Tool tool = FirmwareFlasher::tool(mcu);
    // UF2 and DFU find the board without a port
    if (port.isEmpty() && FirmwareFlasher::needsPort(mcu)) {
        m_result.code = u"missing_port"_s;
        emit status(tr("No serial port selected."));
        say(tr("No serial port selected."));
        return false;
    }
    if (tool == FirmwareFlasher::Tool::Uf2) {
        m_program.clear();
        return true;
    }
    m_program = FirmwareFlasher::findTool(tool);
    if (!m_program.isEmpty() || FirmwareSender::canSend(m_connection->readerInfo()))
        return true;
    if (tool == FirmwareFlasher::Tool::Esptool) {
        m_result.code = u"no_esptool"_s;
        say(tr("esptool not found. OmniSpool ships it when built with "
               "OMNISPOOL_FETCH_ESPTOOL; otherwise install esptool 5 or newer."));
    } else {
        m_result.code = u"no_flash_tool"_s;
        //: %1 = avrdude, dfu-util or bossac
        say(tr("%1 not found. OmniSpool ships it when built with "
               "OMNISPOOL_FETCH_ARDUINO_TOOLS; otherwise install %1.")
                .arg(FirmwareFlasher::toolName(tool)));
    }
    return false;
}

QString FirmwareUpdate::noFirmware(const QString &mcu, const QString &mcuName)
{
    //: %1 = board, %2 = files
    return tr("This program has no firmware for the %1. Missing: %2. A build with "
              "-DOMNISPOOL_BUILD_FIRMWARE=ON adds it if arduino-cli and the Arduino core of the "
              "board are installed (README, Building).")
        .arg(mcuName, FirmwareFlasher::missingFirmware(mcu).join(u", "_s));
}

QStringList FirmwareUpdate::boards(const ReaderInfo &info, const QString &port)
{
    const QSerialPortInfo usb(port);
    return hw::mcuCandidates(info.mcu(), usb.productIdentifier(), usb.vendorIdentifier(), info.board());
}

FirmwareUpdate::Offer FirmwareUpdate::check(const ReaderInfo &info, const QStringList &boards,
                                            const QString &preferred)
{
    Offer o;
    const bool told = info.hasMcu() || !info.board().isEmpty();
    if (boards.size() == 1)
        o.board = boards.first();
    else if (!told || boards.contains(preferred))
        o.board = preferred;
    o.unsure = boards.size() > 1;
    if (o.board.isEmpty())
        return o;
    o.shipped = FirmwareFlasher::bundledFirmware(o.board);
    if (info.firmware() <= 0)
        return o; // no version: maybe foreign firmware
    const bool old = info.protocol() < SP_PROTOCOL_VERSION;
    o.newer = o.shipped.fw > info.firmware();
    o.required = o.newer && old && o.shipped.proto >= SP_PROTOCOL_VERSION;
    o.missing = old && o.shipped.path.isEmpty() && FirmwareFlasher::canFlash(o.board);
    return o;
}

QString FirmwareUpdate::offerText(const ReaderInfo &info, const Offer &offer)
{
    return tr("Firmware update available: the reader runs v%1, this program ships v%2.")
        .arg(info.firmware())
        .arg(offer.shipped.fw);
}

QPair<QString, QString> FirmwareUpdate::boardRefusal(const ReaderInfo &info, const QString &mcu)
{
    if (info.board().isEmpty())
        return {};
    const QString image = hw::boardImage(info.mcu(), info.board());
    if (image.isEmpty())
        return {u"unknown_board"_s, unknownBoard(info.board())};
    if (mcu.isEmpty() || image == mcu)
        return {};
    return {u"wrong_board"_s, wrongBoard(image, mcu)};
}

QPair<QString, QString> FirmwareUpdate::flashRefusal(const QString &mcu) const
{
    QPair<QString, QString> refusal = boardRefusal(m_connection->readerInfo(), mcu);
    if (!refusal.first.isEmpty())
        refusal.second += u' ' + tr("Nothing written.");
    return refusal;
}

QString FirmwareUpdate::wrongBoard(const QString &readerImage, const QString &mcu)
{
    const auto name = [](const QString &id) {
        for (const hw::Mcu &m : hw::mcus()) {
            if (m.id == id)
                return m.name;
        }
        return id;
    };
    //: %1 = reader firmware board, %2 = chosen board
    return tr("The reader runs firmware for the %1, not for the %2; choose the %1 to update it.")
        .arg(name(readerImage), name(mcu));
}

QString FirmwareUpdate::unknownBoard(const QString &readerBoard)
{
    //: %1 = board id the reader firmware reports
    return tr("The reader reports the board %1, which this program does not know or which does "
              "not fit its chip.")
        .arg(readerBoard);
}

bool FirmwareUpdate::start(const Request &request)
{
    if (m_running) {
        m_result.code = u"busy"_s;
        m_result.message = tr("The firmware is already being written.");
        return false;
    }
    m_result = {};
    m_request = request;
    if (request.overWifi) {
        if (!ReaderWifi::canLoadFirmware(m_connection->readerInfo())) {
            m_result.code = u"not_supported"_s;
            say(tr("The reader cannot update itself over Wi-Fi."));
            return false;
        }
    } else {
        if (!canStart(request.mcu, request.port))
            return false;
        if (request.firmware.path.isEmpty()) {
            m_result.code = u"no_firmware"_s;
            say(noFirmware(request.mcu, request.mcuName));
            return false;
        }
        m_request.takesIt = FirmwareSender::canSend(m_connection->readerInfo());
        if (!NetworkReader::isPort(request.port))
            m_request.port = FirmwareFlasher::usablePort(request.mcu, request.port);
        if (m_request.port != request.port)
            //: %1 = serial port, %2 = board
            say(tr("%1 is not used to flash the %2.").arg(request.port, request.mcuName));
    }
    setRunning(true);
    if (request.confirmed) {
        run();
        return true;
    }
    if (!m_asker) {
        fail(u"declined"_s, tr("Cancelled."));
        return true;
    }
    QPointer<FirmwareUpdate> self(this);
    m_asker->ask({u"firmware-flash"_s, Question::Kind::Question, tr("Flash firmware"),
                  question(m_request), tr("Flash"), {}},
                 [self](bool yes) {
                     if (!self)
                         return;
                     if (yes)
                         self->run();
                     else
                         self->fail(u"declined"_s, tr("Cancelled."));
                 });
    return true;
}

void FirmwareUpdate::run()
{
    if (m_connection->isTaskRunning()) {
        fail(u"busy"_s,
             tr("Another action is still running (%1).").arg(m_connection->runningTask()));
        return;
    }
    m_result.port = m_request.port;
    m_checkPending = false;
    m_written = m_cancelled = m_unsure = m_replyLost = false;
    m_before = m_connection->readerInfo().firmware();
    ++m_run;
    if (m_request.overWifi) {
        loadOverWifi();
        return;
    }
    // Identified meanwhile: its board decides again
    if (const auto [code, text] = flashRefusal(m_request.mcu); !code.isEmpty()) {
        emit status(text);
        fail(code, text);
        return;
    }
    // Known and too old: only the boot loader helps
    const ReaderInfo info = m_connection->readerInfo();
    m_request.takesIt = !info.isValid() || FirmwareSender::canSend(info);
    const QString &path = m_request.firmware.path;
    if (NetworkReader::isPort(m_request.port) && !FirmwareSender::canSend(info)) {
        fail(u"not_connected"_s, tr("Connect to the reader first."));
        return;
    }
    if (m_program.isEmpty() && !FirmwareFlasher::isUf2(m_request.mcu)) {
        sendFirmware(); // no tool, the reader is open
        return;
    }
    m_connection->close();
    bool started = false;
    if (FirmwareFlasher::isUf2(m_request.mcu)) {
        say(tr("Flashing %1 via the boot loader drive ...").arg(QDir::toNativeSeparators(path)));
        emit status(tr("Flashing ..."));
        m_process = m_connection->processes()->begin(tr("Flash firmware"));
        started = m_flasher->startUf2(m_request.mcu, m_request.port, path);
    } else {
        say(m_request.port.isEmpty()
                ? tr("Flashing %1 ...").arg(QDir::toNativeSeparators(path))
                : tr("Flashing %1 onto %2 ...").arg(QDir::toNativeSeparators(path), m_request.port));
        emit status(tr("Flashing ..."));
        m_process = m_connection->processes()->begin(tr("Flash firmware"));
        started = m_flasher->startTool(m_request.mcu, m_request.port, path, m_program);
    }
    if (!started) {
        m_connection->processes()->end(m_process);
        fail(u"busy"_s, m_flasher->isRunning() ? tr("The firmware is already being written.")
                                               : tr("Flashing could not be started."));
    }
}

void FirmwareUpdate::onFlashed(bool ok, const QString &error)
{
    m_connection->processes()->end(m_process);
    if (!ok && m_flasher->wasCancelled()) {
        emit status(tr("Flashing cancelled."));
        fail(u"cancelled"_s, tr("Flashing cancelled. The board may have no working firmware "
                                "now; flash it again."));
        return;
    }
    if (!ok) {
        if (m_request.takesIt && !m_written
            && FirmwareFlasher::tool(m_request.mcu) == FirmwareFlasher::Tool::Esptool)
            askReader(error);
        else
            flashFailed(error);
        return;
    }
    // Pico, native USB: the port may come back under another name
    const QString again = m_flasher->reconnectPort();
    if (!again.isEmpty()) {
        m_result.port = again;
        emit portChanged(again);
    } else if (FirmwareFlasher::isUf2(m_request.mcu)) {
        m_result.port.clear(); // not back
    }
    if (m_result.port.isEmpty()) {
        emit status(tr("Firmware written."));
        say(tr("Firmware written. Connect the reader to check its version."));
        setRunning(false);
        emit finished(true);
        return;
    }
    say(tr("Firmware written. Connecting to %1 ...").arg(m_result.port));
    m_checkPending = true;
    QString openError;
    m_result.reopened = m_connection->open(m_result.port, &openError);
    if (!m_result.reopened) {
        const QString text = tr("Could not open %1: %2").arg(m_result.port, openError);
        emit status(text);
        say(text);
    } else if (FirmwareFlasher::tool(m_request.mcu) == FirmwareFlasher::Tool::Esptool) {
        // ESP boards without auto reset stay in the boot loader
        const int run = m_run;
        QTimer::singleShot(ReaderConnection::GreetingDelayMs + ReaderConnection::GreetingTimeoutMs
                               + 500,
                           this, [this, run] {
                               if (run == m_run && m_checkPending)
                                   say(tr("The reader has not reported yet. If the controller "
                                          "did not restart after flashing, press EN or RST "
                                          "once."));
                           });
    }
    setRunning(false);
    emit finished(true);
}

void FirmwareUpdate::flashFailed(const QString &error)
{
    emit status(tr("Flashing failed."));
    // Boot buttons, Programming Port
    const QString prepare = FirmwareFlasher::preparation(m_request.mcu);
    const QString text = tr("Flashing failed: %1").arg(error);
    fail(u"flash_failed"_s, prepare.isEmpty() ? text : text + u'\n' + prepare);
}

// No boot loader, flash unchanged: does the firmware still run?
void FirmwareUpdate::askReader(const QString &error)
{
    m_flashError = error;
    if (!m_connection->open(m_request.port)) {
        flashFailed(error);
        return;
    }
    m_process = m_connection->processes()->begin(tr("Flash firmware"));
    m_connection->processes()->setStep(m_process, tr("Ask the running firmware"));
    m_taking = Taking::Asking;
    m_takingTimer.start(IdentifyMs);
}

void FirmwareUpdate::sendFirmware()
{
    QString error;
    QFile file(m_request.firmware.path);
    QByteArray part;
    if (!file.open(QIODevice::ReadOnly))
        error = tr("%1 could not be read: %2")
                    .arg(QDir::toNativeSeparators(m_request.firmware.path), file.errorString());
    else
        part = FirmwareSender::updatePart(m_request.mcu, file.readAll(), &error);
    if (part.isEmpty()) {
        if (m_taking == Taking::Asking)
            m_taking = Taking::Sending; // not a matter of buttons
        endTaking(error);
        return;
    }
    if (m_taking == Taking::No)
        m_process = m_connection->processes()->begin(tr("Flash firmware"));
    m_taking = Taking::Sending;
    m_takingTimer.stop();
    say(tr("The running firmware takes the update; no boot button needed."));
    emit status(tr("Flashing ..."));
    m_connection->processes()->setStep(m_process, tr("Write the firmware"));
    if (!m_sender->start(part))
        endTaking(tr("The reader does not take the firmware."));
}

void FirmwareUpdate::onSent(bool ok, const QString &error)
{
    if (m_taking != Taking::Sending)
        return;
    if (!ok) {
        endTaking(error);
        return;
    }
    m_taking = Taking::Restarting;
    m_cancelled = false; // came too late
    m_checkPending = true;
    m_result.reopened = true;
    m_unsure = m_sender->isUnsure();
    m_connection->processes()->setStep(m_process, tr("Restart the controller"));
    if (!m_connection->isOpen()) { // over Wi-Fi it is gone already
        m_reopenTries = RejoinMs / ReopenMs;
        m_takingTimer.start(ReopenMs);
        return;
    }
    m_takingTimer.start(RestartMs);
    m_connection->scheduleGreeting(SilentMs); // unless it reports by itself
}

void FirmwareUpdate::loadOverWifi()
{
    m_process = m_connection->processes()->begin(tr("Flash firmware"));
    m_connection->processes()->setStep(m_process, tr("Load the firmware over Wi-Fi"));
    m_taking = Taking::Loading;
    say(tr("The reader loads the firmware over Wi-Fi ..."));
    emit status(tr("Flashing ..."));
    const QStringList quiet{proto::str(SP_ERR_WIFI_FAILED), proto::str(SP_ERR_DOWNLOAD_FAILED),
                            proto::str(SP_ERR_UPDATE_REFUSED), proto::str(SP_ERR_CANCELLED)};
    QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_FW_LOAD)}};
    if (!m_request.address.isEmpty())
        command.insert(proto::str(SP_KEY_URL), m_request.address);
    // Only what the user agreed to
    if (m_request.firmware.fw > 0)
        command.insert(proto::str(SP_KEY_FW), m_request.firmware.fw);
    if (!m_connection->startAction(LoadAction, tr("Flash firmware"), command, 0, quiet)
        && m_taking == Taking::Loading)
        loadFailed(u"no_answer"_s, tr("The reader does not take the firmware."));
}

void FirmwareUpdate::onLoaded(const QJsonObject &reply)
{
    if (const QString code = ReaderConnection::errorCode(reply); !code.isEmpty()) {
        loadFailed(code, code == proto::str(SP_ERR_CANCELLED) ? tr("Flashing cancelled.")
                                                              : ReaderConnection::errorText(reply));
        return;
    }
    m_request.firmware.fw = reply.value(proto::str(SP_KEY_FW)).toInt();
    m_taking = Taking::Sending;
    onSent(true, {});
}

void FirmwareUpdate::loadFailed(const QString &code, const QString &text)
{
    m_connection->processes()->end(m_process);
    m_taking = Taking::No;
    emit status(code == proto::str(SP_ERR_CANCELLED) ? text : tr("Flashing failed."));
    fail(code, text);
}

void FirmwareUpdate::onTakingTimer()
{
    if (m_taking == Taking::Asking) {
        endTaking(m_flashError);
        return;
    }
    if (m_taking == Taking::Confirming)
        endRestart({});
    if (m_taking != Taking::Restarting)
        return;
    if (!m_connection->isOpen() && m_reopenTries-- > 0) {
        if (!m_connection->isOpening())
            m_connection->open(m_request.port);
        m_takingTimer.start(m_connection->isOpen() ? RestartMs : ReopenMs);
        return;
    }
    const bool open = m_connection->isOpen();
    if (!open)
        m_connection->close(); // the search, too
    if (m_unsure) {
        m_checkPending = m_replyLost = false;
        loadFailed(u"no_answer"_s, (open ? tr("The reader does not answer.") : tr("The connection to the reader was lost."))
                                       + u' ' + tr("It is not known whether it has the new firmware."));
        return;
    }
    m_result.reopened = open;
    // An ESP8266 may still copy it: no power failure now
    endRestart(m_cancelled
                   ? tr("Firmware written; the reader restarts with it. Do not unplug it now, connect again in a moment.")
                   : tr("Firmware written, but the reader has not reported yet. Unplug it, plug it in again and connect."));
}

void FirmwareUpdate::endRestart(const QString &message)
{
    m_taking = Taking::No;
    m_takingTimer.stop();
    m_connection->processes()->end(m_process);
    emit status(tr("Firmware written."));
    if (!message.isEmpty())
        say(message);
    setRunning(false);
    emit finished(true);
}

// Not written: the firmware before still runs
void FirmwareUpdate::endTaking(const QString &error)
{
    const bool asked = m_taking == Taking::Asking;
    if (m_taking != Taking::No)
        m_connection->processes()->end(m_process);
    m_taking = Taking::No;
    m_takingTimer.stop();
    if (asked) {
        flashFailed(error);
        return;
    }
    if (m_cancelled) {
        emit status(tr("Flashing cancelled."));
        fail(u"cancelled"_s, tr("Flashing cancelled.") + u' ' + tr("The reader keeps its firmware."));
        return;
    }
    emit status(tr("Flashing failed."));
    fail(u"flash_failed"_s,
         tr("Flashing failed: %1").arg(error) + u'\n' + tr("The reader keeps its firmware."));
}

// First identification after flashing
void FirmwareUpdate::onReaderReady(const QJsonObject &message)
{
    if (m_taking == Taking::Asking) {
        const ReaderInfo info = m_connection->readerInfo();
        if (!FirmwareSender::canSend(info))
            endTaking(m_flashError);
        else if (const auto [code, text] = flashRefusal(m_request.mcu); !code.isEmpty())
            endTaking(text);
        else
            sendFirmware();
        return;
    }
    if (const bool lost = std::exchange(m_replyLost, false); lost || m_taking == Taking::Loading) {
        const int now = message.value(proto::str(SP_KEY_FW)).toInt(-1), wanted = m_request.firmware.fw;
        if (now != wanted || now == m_before) {
            const bool told = wanted > 0 && wanted != m_before && now == m_before;
            m_checkPending = false;
            loadFailed(u"no_answer"_s,
                       (lost ? tr("The connection to the reader was lost.") : tr("The reader restarted.")) + u' '
                       + (told ? tr("The reader keeps its firmware.")
                               : tr("It is not known whether it has the new firmware.")));
            return;
        }
        // Installed, only the reply got lost
        m_taking = Taking::Restarting;
        m_checkPending = m_result.reopened = true;
    }
    if (!m_checkPending)
        return;
    const auto done = qScopeGuard([this] {
        if (m_taking != Taking::Restarting)
            return;
        m_taking = Taking::Confirming;
        m_takingTimer.start(ConfirmMs);
    });
    m_checkPending = false;
    const int fw = message.value(proto::str(SP_KEY_FW)).toInt(-1);
    m_result.readerFw = fw;
    const bool blind = m_request.overWifi || m_unsure;
    if (blind && fw >= 0 && (m_request.firmware.fw <= 0 || (fw == m_before && fw == m_request.firmware.fw))) {
        // The version does not tell which one runs
        say(fw == m_before ? tr("The reader reports firmware v%1 as before. If the new file did not start, the old one "
                                "still runs.").arg(fw)
                           : tr("The reader restarted with firmware v%1.").arg(fw));
        return;
    }
    if (m_request.firmware.fw <= 0)
        return; // own file: nothing to compare
    if (fw == m_request.firmware.fw) {
        say(tr("OK: the reader runs the new firmware v%1.").arg(fw));
        return;
    }
    if (fw >= 0)
        m_result.code = u"version_mismatch"_s;
    say(tr("Warning: the reader reports firmware v%1, expected v%2.")
            .arg(message.value(proto::str(SP_KEY_FW)).toVariant().toString())
            .arg(m_request.firmware.fw));
}
