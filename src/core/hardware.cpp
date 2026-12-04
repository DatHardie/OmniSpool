#include "hardware.h"

using namespace Qt::StringLiterals;

namespace hw {

const QList<Mcu> &mcus()
{
    // id, Name, Firmware vorhanden, WLAN, Bluetooth, eingeschraenkt
    static const QList<Mcu> list = {
        {u"esp8266_d1mini"_s, u"ESP8266 (Wemos/LOLIN D1 mini)"_s, true, true, false, false},
        {u"esp32"_s, u"ESP32 (DevKit)"_s, false, true, true, false},
        {u"esp32c3"_s, u"ESP32-C3"_s, false, true, true, false},
        {u"esp32s3"_s, u"ESP32-S3"_s, false, true, true, false},
        {u"rp2040"_s, u"Raspberry Pi Pico (RP2040)"_s, false, false, false, false},
        {u"picow"_s, u"Raspberry Pi Pico W / Pico 2 W"_s, false, true, true, false},
        {u"avr"_s, u"Arduino Uno / Nano"_s, false, false, false, true},
    };
    return list;
}

const QList<Reader> &readers()
{
    // id, Name, Firmware vorhanden, PC-Geraet
    static const QList<Reader> list = {
        {u"rc522"_s, u"RC522 (MFRC522, SPI)"_s, true, false},
        {u"pn532"_s, u"PN532"_s, false, false},
        {u"pn5180"_s, u"PN5180 (NFC-V)"_s, false, false},
        {u"pn7150"_s, u"PN7150 (NFC-V)"_s, false, false},
        {u"acr122u"_s, u"ACR122U (USB)"_s, false, true},
        {u"proxmark3"_s, u"Proxmark3 Easy (USB)"_s, false, true},
        {u"chameleon"_s, u"Chameleon Ultra (USB/BLE)"_s, false, true},
    };
    return list;
}

QList<BoardPin> boardPins(const QString &mcuId)
{
    // RX/TX fehlen: belegt durch USB-Seriell
    if (mcuId == u"esp8266_d1mini") {
        return {{u"D0"_s, 16, 0}, {u"D1"_s, 5, 0},  {u"D2"_s, 4, 0},
                {u"D3"_s, 0, 'H'}, {u"D4"_s, 2, 'H'}, {u"D5"_s, 14, 0},
                {u"D6"_s, 12, 0}, {u"D7"_s, 13, 0}, {u"D8"_s, 15, 'L'}};
    }
    return {};
}

QList<PinRole> readerPins(const QString &mcuId, const QString &readerId)
{
    if (mcuId == u"esp8266_d1mini" && readerId == u"rc522") {
        return {{u"SDA / SS"_s, 15, false}, {u"RST"_s, 0, false},
                {u"SCK"_s, 14, true}, {u"MOSI"_s, 13, true}, {u"MISO"_s, 12, true}};
    }
    return {};
}

QString pinLabel(const QString &mcuId, int gpio)
{
    for (const BoardPin &p : boardPins(mcuId)) {
        if (p.gpio == gpio)
            return u"%1 (GPIO%2)"_s.arg(p.label).arg(gpio);
    }
    return u"GPIO%1"_s.arg(gpio);
}

} // namespace hw
