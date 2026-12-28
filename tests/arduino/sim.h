// Board of the tests: clock, pins, buses, ports
// The Arduino headers beside it drive it
#ifndef SIM_H
#define SIM_H

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace sim {

using Bytes = std::vector<uint8_t>;

// Only waiting and bus traffic take time
inline uint64_t us = 1000000;
inline uint32_t ms() { return uint32_t(us / 1000); }

struct Pin
{
    bool output = false, pullUp = false;
    int level = 0;                    // as the board drives it
    std::function<int()> chip;        // level a chip drives
    std::function<void(int)> changed; // a chip listens
};
inline std::map<int, Pin> pins;

inline int level(int pin)
{
    const Pin &p = pins[pin];
    return p.output ? p.level : p.chip ? p.chip() : p.pullUp;
}

// Chip behind an NSS pin
class SpiChip
{
public:
    virtual ~SpiChip() = default;
    virtual void select(bool on) = 0;
    virtual uint8_t transfer(uint8_t mosi) = 0;
    int mode = 0; // in another mode it hears nothing
    uint32_t maxHz = UINT32_MAX; // faster: it hears nothing
};
inline std::map<int, SpiChip *> spi; // by NSS pin

class I2cChip
{
public:
    virtual ~I2cChip() = default;
    virtual bool write(const Bytes &data) = 0; // false: NACK
    virtual Bytes read(size_t count) = 0;
    uint32_t maxHz = 400000; // faster: no answer
};
inline std::map<std::pair<int, int>, I2cChip *> i2c; // by SDA pin, address
inline size_t wireBuffer = 256;                      // as the RP2040 core
inline int errors = 0; // what the core does not allow

// Serial port as the PC sees it
struct Port
{
    std::deque<uint8_t> toBoard;
    std::string fromBoard;
    uint64_t wrote = 0; // us of the last byte sent
    uint32_t baud = 0;
    bool open = false;
    size_t rxSize = 256;          // as the ESP32 core
    std::vector<uint32_t> speeds; // of each line sent, 0: garbled
    size_t flushed = 0;           // lines that left the board
};
inline Port serial;

inline void reset()
{
    pins.clear();
    spi.clear();
    i2c.clear();
    wireBuffer = 256;
    errors = 0;
    serial = Port();
}

} // namespace sim

#endif // SIM_H
