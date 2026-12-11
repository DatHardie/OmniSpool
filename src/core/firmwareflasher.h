#ifndef FIRMWAREFLASHER_H
#define FIRMWAREFLASHER_H

#include <QObject>
#include <QStringList>

class QProcess;

// Writes the reader firmware with esptool
class FirmwareFlasher : public QObject
{
    Q_OBJECT

public:
    struct Firmware
    {
        QString path;
        int fw = 0;      // 0 = unknown (own file)
        int proto = 0;
    };

    explicit FirmwareFlasher(QObject *parent = nullptr);

    static bool canFlash(const QString &mcuId);
    static QString findEsptool();
    static Firmware bundledFirmware(const QString &mcuId);
    static QString portLocation(const QString &portName);
    static QStringList arguments(const QString &mcuId, const QString &port, const QString &file);
    static int progressPercent(const QString &line);
    // Phase of an esptool line, empty if none
    static QString stepText(const QString &line);

    bool isRunning() const;
    bool start(const QString &esptool, const QStringList &arguments);

signals:
    void outputLine(const QString &line);
    void progress(int percent);
    void step(const QString &text);
    void finished(bool ok, const QString &error);
    void runningChanged(bool running);

private:
    void readOutput();

    QProcess *m_process = nullptr;
    QByteArray m_buffer;
    QString m_lastLine;
    QString m_errorLine;
};

#endif // FIRMWAREFLASHER_H
