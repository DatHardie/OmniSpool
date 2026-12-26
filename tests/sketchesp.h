// The ESP32's end of arduino/sketch.cpp, with an app
// Hashes and flash memory of arduino/esp32
#ifndef SKETCHESP_H
#define SKETCHESP_H

#include "fakewires.h"
#include "sketchboard.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QTest>

#include <algorithm>

// After Qt: Arduino has a macro F
#include "arduino/esp32/esp32.h"
#include "arduino/esp32/hal/usb_serial_jtag_ll.h"

#include <OsuNet.h>
#undef F

namespace sim {
std::string md5(const std::string &data)
{
    return QCryptographicHash::hash(QByteArray::fromStdString(data), QCryptographicHash::Md5).toHex().toStdString();
}
std::string sha256(const std::string &data)
{
    return QCryptographicHash::hash(QByteArray::fromStdString(data), QCryptographicHash::Sha256).toStdString();
}
std::string hmacSha256(const std::string &key, const std::string &data)
{
    return QMessageAuthenticationCode::hash(QByteArray::fromStdString(data), QByteArray::fromStdString(key),
                                            QCryptographicHash::Sha256).toStdString();
}
} // namespace sim

namespace {
osu::Stored g_stored;
bool g_saves = true;
} // namespace

// OsuStore.cpp writes the flash memory
namespace osu {
Stored load() { return g_stored; }
bool save(const Stored &stored)
{
    if (!g_saves)
        return false;
    g_stored = stored;
    // Written anew: readable, without a bad password
    g_stored.readable = true;
    if (!stored.access.isGood())
        g_stored.access = {};
    return true;
}
} // namespace osu

namespace {

// No request is left in any buffer
bool lineIsWiped()
{
    const std::string lines = lineBuffers();
    const char *net = osu::net::lineBuffer();
    return lines == std::string(lines.size(), '\0')
        && (!net || std::string(net, MaxLine) == std::string(MaxLine, '\0'))
        && std::all_of(sim::netInput, sim::netInput + sim::netInputSize, [](uint8_t b) { return b == 0; });
}

// The same lines over the native USB port
class UsbApp : public SketchLine
{
public:
    QList<QByteArray> talk(const QByteArray &data) override
    {
        sim::sendUsb(data.toStdString());
        for (int i = 0; i < 3 || !sim::usb.toBoard.empty(); i++)
            loop();
        return linesOf(&sim::usb.fromBoard);
    }
};

// An app in the network
class NetApp : public SketchLine
{
public:
    NetApp() { sim::calls.push_back(socket); }
    QList<QByteArray> talk(const QByteArray &data) override
    {
        socket->toBoard += data.toStdString();
        for (int i = 0; i < 3 || (socket->open && !socket->toBoard.empty()); i++)
            loop();
        return linesOf(&socket->fromBoard);
    }
    QJsonObject firstLine() { return QJsonDocument::fromJson(talk({}).value(0)).object(); }

    std::shared_ptr<sim::Socket> socket = std::make_shared<sim::Socket>();
};

} // namespace

#endif // SKETCHESP_H
