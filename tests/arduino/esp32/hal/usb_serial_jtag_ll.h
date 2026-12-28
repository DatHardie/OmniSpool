// USB-Serial/JTAG port of newer ESP32 chips
#ifndef USB_SERIAL_JTAG_LL_H
#define USB_SERIAL_JTAG_LL_H

#include <Arduino.h>

namespace sim {

struct UsbPort
{
    std::string early; // in the chip since before begin()
    std::string toBoard, fromBoard;
    size_t room = 256; // the core's receive buffer
    bool begun = false, deaf = false; // deaf: its interrupt is off
};
inline UsbPort usb;

// Data from the PC, unread so far
inline void sendUsb(const std::string &data)
{
    if (usb.early.empty() && !usb.deaf) // unread, it blocks all others
        usb.toBoard += data.substr(0, usb.room - std::min(usb.room, usb.toBoard.size()));
}

} // namespace sim

class HWCDC : public Stream
{
public:
    // A new queue; no interrupt meanwhile
    size_t setRxBufferSize(size_t size)
    {
        if (sim::usb.begun && !sim::usb.deaf)
            sim::errors++;
        sim::usb.toBoard.clear();
        return sim::usb.room = size;
    }
    void begin(unsigned long = 0) { sim::usb.begun = true; }
    int available() override { return int(sim::usb.toBoard.size()); }
    int peek() override { return available() ? uint8_t(sim::usb.toBoard[0]) : -1; }
    int read() override
    {
        const int b = peek();
        if (b >= 0)
            sim::usb.toBoard.erase(0, 1);
        return b;
    }
    using Print::write;
    size_t write(uint8_t b) override
    {
        sim::usb.fromBoard += char(b);
        return 1;
    }
};

inline int usb_serial_jtag_ll_rxfifo_data_available() { return !sim::usb.early.empty(); }
inline int usb_serial_jtag_ll_read_rxfifo(uint8_t *data, uint32_t size)
{
    const size_t n = std::min<size_t>(size, sim::usb.early.size());
    memcpy(data, sim::usb.early.data(), n);
    sim::usb.early.erase(0, n);
    return int(n);
}

constexpr uint32_t USB_SERIAL_JTAG_INTR_SERIAL_OUT_RECV_PKT = 4;
inline void usb_serial_jtag_ll_disable_intr_mask(uint32_t) { sim::usb.deaf = true; }
inline void usb_serial_jtag_ll_ena_intr_mask(uint32_t) { sim::usb.deaf = false; }

#endif // USB_SERIAL_JTAG_LL_H
