#include "firmwareflasher.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QtEndian>

#include <algorithm>
#include <iterator>

#if defined(Q_OS_WIN)
#include <io.h>
#elif defined(Q_OS_UNIX)
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

namespace {
const auto D1Mini = "esp8266_d1mini"_L1;
// esptool --chip names, also our ids
const QLatin1StringView Esp32Chips[] = {"esp32"_L1, "esp32s2"_L1, "esp32s3"_L1,
                                        "esp32c3"_L1, "esp32c5"_L1, "esp32c6"_L1,
                                        "esp32h2"_L1, "esp32p4"_L1, "esp32s31"_L1};

QString exeName(const QString &name)
{
#ifdef Q_OS_WIN
    return name + u".exe"_s;
#else
    return name;
#endif
}

const auto Rp2040 = "rp2040"_L1;
const auto Rp2350 = "rp2350"_L1;
// pico-sdk 2.3.1 boot/uf2.h
constexpr quint32 Uf2Magic0 = 0x0A324655u;
constexpr quint32 Uf2Magic1 = 0x9E5D5157u;
constexpr quint32 Uf2MagicEnd = 0x0AB16F30u;
constexpr quint32 Uf2FamilyPresent = 0x00002000u;
constexpr quint32 Rp2040Family = 0xe48bff56u;
constexpr quint32 AbsoluteFamily = 0xe48bff57u;
constexpr quint32 Rp2350ArmS = 0xe48bff59u;
constexpr quint32 Rp2350Riscv = 0xe48bff5au;
constexpr quint32 Rp2350ArmNs = 0xe48bff5bu;
constexpr quint16 RaspberryPiVid = 0x2e8a; // arduino-pico boards.txt
constexpr qsizetype Uf2BlockSize = 512;
constexpr qsizetype Uf2Chunk = 32 * Uf2BlockSize;

QString chipName(const QString &mcuId)
{
    return mcuId == Rp2040 ? u"RP2040"_s : u"RP2350"_s;
}

// INFO_UF2.TXT of the boot ROMs
QString boardId(const QString &mcuId)
{
    return mcuId == Rp2040 ? u"RPI-RP2"_s : u"RP2350"_s;
}

bool uf2FamilyFits(const QString &mcuId, quint32 family)
{
    if (mcuId == Rp2040)
        return family == Rp2040Family;
    return family == AbsoluteFamily || family == Rp2350ArmS || family == Rp2350Riscv
        || family == Rp2350ArmNs;
}

bool syncToDisk(QFile &file)
{
    if (!file.flush())
        return false;
#if defined(Q_OS_WIN)
    return _commit(file.handle()) == 0;
#elif defined(Q_OS_UNIX)
    return ::fsync(file.handle()) == 0;
#else
    return true;
#endif
}
}

FirmwareFlasher::FirmwareFlasher(QObject *parent)
    : QObject(parent)
{
}

bool FirmwareFlasher::canFlash(const QString &mcuId)
{
    return mcuId == D1Mini || isUf2(mcuId)
        || std::find(std::begin(Esp32Chips), std::end(Esp32Chips), mcuId) != std::end(Esp32Chips);
}

bool FirmwareFlasher::isUf2(const QString &mcuId)
{
    return mcuId == Rp2040 || mcuId == Rp2350;
}

// OMNISPOOL_ESPTOOL, shipped copy, then PATH
QString FirmwareFlasher::findEsptool()
{
    const QString env = qEnvironmentVariable("OMNISPOOL_ESPTOOL");
    if (!env.isEmpty())
        return QFileInfo(env).isExecutable() ? env : QString();
    const QString shipped = QDir(QCoreApplication::applicationDirPath())
                                .filePath(u"esptool/"_s + exeName(u"esptool"_s));
    if (QFileInfo(shipped).isExecutable())
        return shipped;
    return QStandardPaths::findExecutable(u"esptool"_s);
}

// Shipped .bin or .uf2 with matching .json, else empty
FirmwareFlasher::Firmware FirmwareFlasher::bundledFirmware(const QString &mcuId)
{
    if (!canFlash(mcuId))
        return {};
    QString dir = qEnvironmentVariable("OMNISPOOL_FIRMWARE_DIR");
    if (dir.isEmpty())
        dir = QDir(QCoreApplication::applicationDirPath()).filePath(u"firmware"_s);
    const QString base = QDir(dir).filePath(u"OmniSpool-"_s + mcuId);
    const QString image = base + (isUf2(mcuId) ? u".uf2"_s : u".bin"_s);
    QFile json(base + u".json"_s);
    if (!QFileInfo(image).isFile() || !json.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject o = QJsonDocument::fromJson(json.readAll()).object();
    const int fw = o.value(u"fw").toInt(0);
    const int proto = o.value(u"proto").toInt(0);
    if (o.value(u"mcu").toString() != mcuId || fw <= 0 || proto <= 0)
        return {};
    return {image, fw, proto};
}

QString FirmwareFlasher::portLocation(const QString &portName)
{
    const QString location = QSerialPortInfo(portName).systemLocation();
    if (!location.isEmpty())
        return location;
#ifdef Q_OS_WIN
    return portName;
#else
    return portName.startsWith(u'/') ? portName : u"/dev/"_s + portName;
#endif
}

// Same settings as the Arduino core uploads
QStringList FirmwareFlasher::arguments(const QString &mcuId, const QString &port,
                                       const QString &file)
{
    if (!canFlash(mcuId) || isUf2(mcuId) || port.isEmpty() || file.isEmpty())
        return {};
    const QString chip = mcuId == D1Mini ? u"esp8266"_s : mcuId;
    QStringList args{u"--chip"_s, chip, u"--port"_s, port, u"--baud"_s, u"921600"_s,
                     u"--before"_s, u"default-reset"_s, u"--after"_s, u"hard-reset"_s,
                     u"write-flash"_s};
    // ESP32: merged image, keep its header
    if (mcuId != D1Mini)
        args << u"-z"_s << u"--flash-mode"_s << u"keep"_s << u"--flash-freq"_s << u"keep"_s
             << u"--flash-size"_s << u"keep"_s;
    return args << u"0x0"_s << file;
}

// esptool progress lines end in "NN.N%"
int FirmwareFlasher::progressPercent(const QString &line)
{
    static const QRegularExpression re(u"(\\d{1,3}(?:\\.\\d+)?)\\s*%"_s);
    QRegularExpressionMatch last;
    for (QRegularExpressionMatchIterator it = re.globalMatch(line); it.hasNext();)
        last = it.next();
    if (!last.hasMatch())
        return -1;
    const double value = last.captured(1).toDouble();
    return value <= 100.0 ? int(value) : -1;
}

// Messages of esptool 5.7.0 (loader.py, cmds.py)
QString FirmwareFlasher::stepText(const QString &line)
{
    if (line.startsWith(u"Connecting"_s))
        return tr("Connect to the controller");
    if (line.startsWith(u"Detecting chip type"_s))
        return tr("Detect the chip");
    if (line.startsWith(u"Uploading stub flasher"_s) || line.startsWith(u"Running stub flasher"_s))
        return tr("Start the flasher stub");
    if (line.startsWith(u"Changing baud rate"_s))
        return tr("Change the transfer speed");
    if (line.startsWith(u"Configuring flash size"_s))
        return tr("Configure the flash memory");
    if (line.startsWith(u"Flash will be erased"_s) || line.startsWith(u"Erasing flash"_s))
        return tr("Erase the flash memory");
    if (line.startsWith(u"Writing at"_s))
        return tr("Write the firmware");
    if (line.startsWith(u"Verifying written data"_s))
        return tr("Verify the written data");
    if (line.startsWith(u"Waiting for the chip to reconnect"_s))
        return tr("Wait for the chip to reconnect");
    if (line.startsWith(u"Hard resetting"_s) || line.startsWith(u"Soft resetting"_s)
        || line.startsWith(u"Leaving"_s))
        return tr("Restart the controller");
    return {};
}

// Blocks with magic numbers and the chip's family
QString FirmwareFlasher::uf2Problem(const QString &mcuId, const QByteArray &image)
{
    if (!isUf2(mcuId))
        return tr("This microcontroller is not flashed with UF2 files.");
    if (image.isEmpty() || image.size() % Uf2BlockSize != 0)
        return tr("Not a UF2 file.");
    bool chipBlock = false;
    for (qsizetype at = 0; at < image.size(); at += Uf2BlockSize) {
        const auto *b = reinterpret_cast<const uchar *>(image.constData() + at);
        if (qFromLittleEndian<quint32>(b) != Uf2Magic0
            || qFromLittleEndian<quint32>(b + 4) != Uf2Magic1
            || qFromLittleEndian<quint32>(b + 508) != Uf2MagicEnd)
            return tr("Not a UF2 file.");
        const quint32 flags = qFromLittleEndian<quint32>(b + 8);
        const quint32 family = qFromLittleEndian<quint32>(b + 28);
        if (!(flags & Uf2FamilyPresent) || !uf2FamilyFits(mcuId, family))
            return tr("The UF2 file is not for the %1.").arg(chipName(mcuId));
        chipBlock = chipBlock || family != AbsoluteFamily;
    }
    return chipBlock ? QString() : tr("The UF2 file is not for the %1.").arg(chipName(mcuId));
}

// OMNISPOOL_UF2_DRIVES, else mounted FAT volumes
QStringList FirmwareFlasher::uf2Drives()
{
    const QString env = qEnvironmentVariable("OMNISPOOL_UF2_DRIVES");
    if (!env.isEmpty())
        return env.split(QDir::listSeparator(), Qt::SkipEmptyParts);
    QStringList roots;
    for (const QStorageInfo &v : QStorageInfo::mountedVolumes()) {
        const QString type = QString::fromLatin1(v.fileSystemType()).toLower();
        if (v.isValid() && v.isReady() && !v.isReadOnly()
            && (type.contains(u"fat"_s) || type == u"msdos"))
            roots << v.rootPath();
    }
    return roots;
}

QString FirmwareFlasher::findUf2Drive(const QString &mcuId)
{
    if (!isUf2(mcuId))
        return {};
    for (const QString &root : uf2Drives()) {
        QFile info(QDir(root).filePath(u"INFO_UF2.TXT"_s));
        if (!QFileInfo(root).isWritable() || !info.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        const QStringList lines = QString::fromLatin1(info.read(4096)).split(u'\n');
        for (const QString &line : lines) {
            if (line.startsWith(u"Board-ID:"_s) && line.mid(9).trimmed() == boardId(mcuId))
                return root;
        }
    }
    return {};
}

bool FirmwareFlasher::isRunning() const
{
    return m_process != nullptr || m_uf2 != Uf2Step::Idle;
}

void FirmwareFlasher::setUf2Timeout(int ms)
{
    m_uf2Timeout = ms;
}

QString FirmwareFlasher::reconnectPort() const
{
    return m_reconnectPort;
}

bool FirmwareFlasher::startUf2(const QString &mcuId, const QString &port, const QString &file)
{
    if (isRunning() || !isUf2(mcuId) || file.isEmpty())
        return false;
    m_uf2Mcu = mcuId;
    m_uf2Port = port;
    m_uf2File = file;
    m_uf2Serial = port.isEmpty() ? QString() : QSerialPortInfo(port).serialNumber();
    m_reconnectPort.clear();
    m_uf2Image.clear();
    m_uf2Written = 0;
    if (!m_uf2Timer) {
        m_uf2Timer = new QTimer(this);
        connect(m_uf2Timer, &QTimer::timeout, this, &FirmwareFlasher::uf2Tick);
    }
    m_uf2 = Uf2Step::Start;
    emit runningChanged(true);
    m_uf2Timer->start(0);
    return true;
}

void FirmwareFlasher::uf2Tick()
{
    switch (m_uf2) {
    case Uf2Step::Idle:
        m_uf2Timer->stop();
        return;
    case Uf2Step::Start: {
        QFile in(m_uf2File);
        if (!in.open(QIODevice::ReadOnly)) {
            finishUf2(false, tr("%1 could not be read: %2")
                                 .arg(QDir::toNativeSeparators(m_uf2File), in.errorString()));
            return;
        }
        m_uf2Image = in.readAll();
        if (const QString problem = uf2Problem(m_uf2Mcu, m_uf2Image); !problem.isEmpty()) {
            finishUf2(false, problem);
            return;
        }
        // Already in the boot loader: no reset
        if (findUf2Drive(m_uf2Mcu).isEmpty() && !m_uf2Port.isEmpty()) {
            emit step(tr("Restart the controller into its boot loader"));
            QSerialPort serial(m_uf2Port);
            if (serial.open(QIODevice::ReadWrite)) {
                // arduino-pico: 1200 baud with DTR off
                serial.setBaudRate(1200);
                serial.setDataTerminalReady(false);
                serial.close();
            } else {
                emit outputLine(tr("%1 could not be opened for the boot loader reset: %2")
                                    .arg(m_uf2Port, serial.errorString()));
            }
        }
        emit step(tr("Wait for the boot loader drive"));
        m_uf2Clock.start();
        m_uf2 = Uf2Step::WaitDrive;
        m_uf2Timer->start(200);
        return;
    }
    case Uf2Step::WaitDrive: {
        const QString drive = findUf2Drive(m_uf2Mcu);
        if (drive.isEmpty()) {
            if (m_uf2Clock.elapsed() > m_uf2Timeout)
                finishUf2(false, tr("No boot loader drive of the %1 found. Hold BOOTSEL while "
                                    "plugging the board in, wait until its drive appears (on "
                                    "Linux it must be mounted) and flash again.")
                                     .arg(chipName(m_uf2Mcu)));
            return;
        }
        m_portsInBootLoader.clear();
        for (const QSerialPortInfo &p : QSerialPortInfo::availablePorts())
            m_portsInBootLoader << p.portName();
        m_uf2Target = QDir(drive).filePath(u"OmniSpool.uf2"_s);
        emit outputLine(tr("Boot loader drive: %1").arg(QDir::toNativeSeparators(drive)));
        emit step(tr("Write the firmware"));
        m_uf2 = Uf2Step::Write;
        m_uf2Timer->start(0);
        return;
    }
    case Uf2Step::Write: {
        if (!m_uf2Out) {
            m_uf2Out = new QFile(m_uf2Target, this);
            if (!m_uf2Out->open(QIODevice::WriteOnly)) {
                finishUf2(false, tr("Writing to %1 failed: %2")
                                     .arg(QDir::toNativeSeparators(m_uf2Target),
                                          m_uf2Out->errorString()));
                return;
            }
        }
        const QByteArray chunk = m_uf2Image.mid(m_uf2Written, Uf2Chunk);
        const bool last = m_uf2Written + chunk.size() >= m_uf2Image.size();
        // Sync per chunk: real progress, no long freeze
        const bool written = m_uf2Out->write(chunk) == chunk.size();
        const bool synced = written && syncToDisk(*m_uf2Out);
        if (!written || (!synced && !last)) {
            const QString why = m_uf2Out->error() != QFileDevice::NoError
                                    ? m_uf2Out->errorString()
                                    : qt_error_string();
            finishUf2(false, tr("Writing to %1 failed: %2")
                                 .arg(QDir::toNativeSeparators(m_uf2Target), why));
            return;
        }
        m_uf2Written += chunk.size();
        emit progress(int(m_uf2Written * 100 / m_uf2Image.size()));
        if (!last)
            return;
        // The boot loader restarts after the last block
        if (!synced)
            emit outputLine(tr("The drive reported an error after the last block; the board "
                               "may already have restarted."));
        m_uf2Out->close();
        delete m_uf2Out;
        m_uf2Out = nullptr;
        emit step(tr("Wait for the chip to reconnect"));
        m_uf2Clock.restart();
        m_uf2 = Uf2Step::WaitPort;
        m_uf2Timer->start(200);
        return;
    }
    case Uf2Step::WaitPort: {
        for (const QSerialPortInfo &p : QSerialPortInfo::availablePorts()) {
            const bool fresh = !m_portsInBootLoader.contains(p.portName());
            const bool same = m_uf2Serial.isEmpty()
                                  ? fresh && (p.portName() == m_uf2Port
                                              || p.vendorIdentifier() == RaspberryPiVid)
                                  : p.serialNumber() == m_uf2Serial;
            if (same) {
                m_reconnectPort = p.portName();
                finishUf2(true, {});
                return;
            }
        }
        if (m_uf2Clock.elapsed() > m_uf2Timeout) {
            emit outputLine(tr("The reader did not come back as a serial port; connect it "
                               "manually."));
            finishUf2(true, {});
        }
        return;
    }
    }
}

void FirmwareFlasher::finishUf2(bool ok, const QString &error)
{
    m_uf2Timer->stop();
    delete m_uf2Out;
    m_uf2Out = nullptr;
    m_uf2 = Uf2Step::Idle;
    m_uf2Image.clear();
    emit runningChanged(false);
    emit finished(ok, error);
}

bool FirmwareFlasher::start(const QString &esptool, const QStringList &arguments)
{
    if (isRunning() || esptool.isEmpty() || arguments.isEmpty())
        return false;
    m_buffer.clear();
    m_lastLine.clear();
    m_errorLine.clear();
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(u"NO_COLOR"_s, u"1"_s);
    m_process->setProcessEnvironment(env);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &FirmwareFlasher::readOutput);
    connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        readOutput();
        m_buffer.append('\n');
        readOutput();
        const bool ok = status == QProcess::NormalExit && code == 0;
        QString error;
        if (status != QProcess::NormalExit)
            error = tr("esptool crashed.");
        else if (!ok && !m_errorLine.isEmpty())
            error = m_errorLine;
        else if (!ok)
            error = m_lastLine.isEmpty() ? tr("esptool ended with code %1.").arg(code) : m_lastLine;
        m_process->deleteLater();
        m_process = nullptr;
        emit runningChanged(false);
        emit finished(ok, error);
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart || !m_process)
            return;
        const QString text = m_process->errorString();
        m_process->deleteLater();
        m_process = nullptr;
        emit runningChanged(false);
        emit finished(false, tr("esptool could not be started: %1").arg(text));
    });
    emit runningChanged(true);
    m_process->start(esptool, arguments);
    return true;
}

// Lines end with \n or \r
void FirmwareFlasher::readOutput()
{
    if (m_process)
        m_buffer.append(m_process->readAllStandardOutput());
    for (;;) {
        const qsizetype n = m_buffer.indexOf('\n');
        const qsizetype r = m_buffer.indexOf('\r');
        const qsizetype end = n < 0 ? r : r < 0 ? n : qMin(n, r);
        if (end < 0)
            return;
        const QString line = QString::fromUtf8(m_buffer.left(end)).trimmed();
        m_buffer.remove(0, end + 1);
        if (line.isEmpty())
            continue;
        const QString phase = stepText(line);
        if (!phase.isEmpty())
            emit step(phase);
        const int percent = progressPercent(line);
        if (percent >= 0) {
            emit progress(percent);
            continue;
        }
        m_lastLine = line;
        // esptool 5: "ERROR: A fatal error occurred: ..."
        if (line.startsWith(u"ERROR"_s) || line.contains(u"fatal error"_s, Qt::CaseInsensitive))
            m_errorLine = line;
        emit outputLine(line);
    }
}
