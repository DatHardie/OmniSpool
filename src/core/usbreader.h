#ifndef USBREADER_H
#define USBREADER_H

#include "firmwareflasher.h"

#include <QString>

// A reader that answered over USB before
struct UsbReader
{
    QString mcu;  // hw::Mcu::id
    QString chip; // as reported; empty: none found

    // Board and chip; empty: unknown
    QString name() const;

    // Stays with the board; empty: no USB device
    static QString device(const FirmwareFlasher::Port &port);
    // Same kind without serial number, in another socket
    static bool mayBe(const QString &device, const QString &other);

    // By USB device, not by port name
    static UsbReader known(const FirmwareFlasher::Port &port);
    void remember(const FirmwareFlasher::Port &port) const;
    static void forget(const FirmwareFlasher::Port &port);
};

#endif // USBREADER_H
