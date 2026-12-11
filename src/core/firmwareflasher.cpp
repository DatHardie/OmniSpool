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
#include <QSerialPortInfo>
#include <QStandardPaths>

#include <algorithm>
#include <iterator>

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
}

FirmwareFlasher::FirmwareFlasher(QObject *parent)
    : QObject(parent)
{
}

bool FirmwareFlasher::canFlash(const QString &mcuId)
{
    return mcuId == D1Mini
        || std::find(std::begin(Esp32Chips), std::end(Esp32Chips), mcuId) != std::end(Esp32Chips);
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

// Shipped .bin with matching .json, else empty
FirmwareFlasher::Firmware FirmwareFlasher::bundledFirmware(const QString &mcuId)
{
    if (!canFlash(mcuId))
        return {};
    QString dir = qEnvironmentVariable("OMNISPOOL_FIRMWARE_DIR");
    if (dir.isEmpty())
        dir = QDir(QCoreApplication::applicationDirPath()).filePath(u"firmware"_s);
    const QString base = QDir(dir).filePath(u"OmniSpool-"_s + mcuId);
    QFile json(base + u".json"_s);
    if (!QFileInfo(base + u".bin"_s).isFile() || !json.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject o = QJsonDocument::fromJson(json.readAll()).object();
    const int fw = o.value(u"fw").toInt(0);
    const int proto = o.value(u"proto").toInt(0);
    if (o.value(u"mcu").toString() != mcuId || fw <= 0 || proto <= 0)
        return {};
    return {base + u".bin"_s, fw, proto};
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
    if (!canFlash(mcuId) || port.isEmpty() || file.isEmpty())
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

bool FirmwareFlasher::isRunning() const
{
    return m_process != nullptr;
}

bool FirmwareFlasher::start(const QString &esptool, const QStringList &arguments)
{
    if (m_process || esptool.isEmpty() || arguments.isEmpty())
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
