#ifndef FIRMWAREFLASHER_H
#define FIRMWAREFLASHER_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTemporaryDir>

#include <functional>
#include <memory>

class QFile;
class QProcess;
class QTimer;

// Writes the reader firmware: esptool, avrdude, dfu-util, bossac or UF2
class FirmwareFlasher : public QObject
{
    Q_OBJECT

public:
    enum class Tool { None, Esptool, Uf2, Avrdude, DfuUtil, Bossac };

    struct Firmware
    {
        QString path;
        int fw = 0;      // 0 = unknown (own file)
        int proto = 0;
    };

    struct Port
    {
        QString name;
        QString location;
        quint16 vid = 0;
        quint16 pid = 0;
        QString serial;
    };

    explicit FirmwareFlasher(QObject *parent = nullptr);

    static bool canFlash(const QString &mcuId);
    static bool isUf2(const QString &mcuId);
    static Tool tool(const QString &mcuId);
    static QString toolName(Tool tool); // program name, e.g. "avrdude"
    static QString findTool(Tool tool);
    static Firmware bundledFirmware(const QString &mcuId);
    // Folder next to the program, may not exist
    static QString firmwareDir();
    // Files bundledFirmware() lacks or rejects
    static QStringList missingFirmware(const QString &mcuId);
    // UF2 boot loader drive or DFU: no serial port needed
    static bool needsPort(const QString &mcuId);
    // Empty if this flash must not touch it
    static QString usablePort(const QString &mcuId, const QString &port);
    // Tests: another port list; null: the system's
    static void setPortSource(std::function<QList<Port>()> source);
    // File dialog patterns, e.g. "*.uf2 *.bin *.hex"
    static QString filePatterns(const QString &mcuId);
    // What the user does before flashing; empty if nothing
    static QString preparation(const QString &mcuId, bool failed = false);
    static QString portLocation(const QString &portName);
    // ESP32: esptool writes the file from 0
    static bool isWholeImage(const QString &mcu, const QString &path);
    // By name, device file or link; empty: none
    static Port usbPort(const QString &port);
    static QStringList arguments(const QString &mcuId, const QString &port, const QString &file,
                                 const QString &program = {});
    // Display boards: writes around the settings, parts in dir; empty if impossible
    static QStringList keepSettings(const QString &mcuId, const QStringList &arguments, const QString &dir);
    // Second try (Nano with the old boot loader), else empty
    static QStringList fallbackArguments(const QString &mcuId, const QString &port,
                                         const QString &file, const QString &program = {});
    static int progressPercent(const QString &line);
    // Phase of an esptool line, empty if none
    static QString stepText(const QString &line);
    // Empty if the UF2 image fits the chip
    static QString uf2Problem(const QString &mcuId, const QByteArray &image);
    // UF2, .bin or Intel HEX to UF2; empty and error if impossible
    static QByteArray toUf2(const QString &mcuId, const QByteArray &file, QString *error = nullptr);
    static QStringList uf2Drives();
    static QStringList findUf2Drives(const QString &mcuId);
    // Device files of Pico drives nobody mounted (Linux)
    static QStringList unmountedUf2Drives(const QString &mcuId);

    bool isRunning() const;
    // Ends the tool or the wait; finished(false)
    void cancel();
    bool wasCancelled() const { return m_cancelled; }
    bool start(const QString &program, const QStringList &arguments,
               const QStringList &fallback = {});
    // Flashing tool with the board's resets and port changes
    bool startTool(const QString &mcuId, const QString &port, const QString &file,
                   const QString &program);
    // Boot loader drive: reset, copy, wait for the port
    bool startUf2(const QString &mcuId, const QString &port, const QString &file);
    void setUf2Timeout(int ms);
    void setPortTimeout(int ms);   // boot loader and sketch port
    QString reconnectPort() const; // port after the flash

signals:
    void outputLine(const QString &line);
    void progress(int percent);
    void step(const QString &text);
    void finished(bool ok, const QString &error);
    void runningChanged(bool running);

private:
    enum class Uf2Step { Idle, Start, WaitDrive, Write, WaitPort };
    enum class PortStep { Idle, WaitBoot, Tool, WaitApp };

    void readOutput();
    void uf2Tick();
    void mountUf2Drive();
    void endProcess();
    void finishUf2(bool ok, const QString &error);
    void portTick();
    void finishPort(bool ok, const QString &error);
    void processDone(bool ok, const QString &error);

    QProcess *m_process = nullptr;
    std::unique_ptr<QTemporaryDir> m_parts;
    QString m_program;
    QStringList m_fallback;
    bool m_cancelled = false;
    QByteArray m_buffer;
    QString m_lastLine;
    QString m_errorLine;

    QTimer *m_uf2Timer = nullptr;
    Uf2Step m_uf2 = Uf2Step::Idle;
    QString m_uf2Mcu;
    QString m_uf2Port;
    QString m_uf2Serial;
    QString m_uf2File;
    QString m_uf2Target;
    QString m_reconnectPort;
    QFile *m_uf2Out = nullptr;
    QByteArray m_uf2Image;
    qsizetype m_uf2Written = 0;
    QStringList m_uf2OtherDrives; // there before the reset
    int m_uf2Unmounted = 0;       // ticks with an unmounted drive
    QStringList m_portsInBootLoader;
    QElapsedTimer m_uf2Clock;
    int m_uf2Timeout = 30000;
    bool m_uf2SyncFailed = false; // at the last block

    QTimer *m_portTimer = nullptr;
    PortStep m_portStep = PortStep::Idle;
    QString m_portMcu;
    QString m_portFile;
    QString m_portProgram;
    QString m_portOriginal;
    QString m_portSerial;
    QString m_bootKey; // port, vid, pid of the boot loader
    QElapsedTimer m_bootClock;
    QElapsedTimer m_portClock;
    int m_portTimeout = 15000;
};

#endif // FIRMWAREFLASHER_H
