// Arduino functions the firmware uses, on the PC
#ifndef ARDUINO_H
#define ARDUINO_H

#include "sim.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using std::max;
using std::min;
typedef uint8_t byte;

#define PROGMEM
#define PGM_P const char *
#define PSTR(s) (s)
class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper *>(s))
#define pgm_read_byte(p) (*reinterpret_cast<const uint8_t *>(p))
#define pgm_read_ptr(p) (*(p))
#define strcmp_P strcmp
#define strncmp_P strncmp
#define strlen_P strlen
#define memcmp_P memcmp

#define LOW 0
#define HIGH 1
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define MSBFIRST 1

// 32 bits as on the boards: starts over
inline uint32_t millis() { return sim::ms(); }
inline void delay(unsigned long ms) { sim::us += uint64_t(ms) * 1000; }
inline void delayMicroseconds(unsigned int us) { sim::us += us; }
inline void yield() { sim::us += 50; }

inline void pinMode(int pin, int mode)
{
    sim::pins[pin].output = mode == OUTPUT;
    sim::pins[pin].pullUp = mode == INPUT_PULLUP;
}
inline int digitalRead(int pin)
{
    sim::us += 1;
    return sim::level(pin);
}
inline void digitalWrite(int pin, int level)
{
    sim::Pin &p = sim::pins[pin];
    if (std::exchange(p.level, level) == level)
        return;
    if (p.changed)
        p.changed(level);
    const auto chip = sim::spi.find(pin);
    if (chip != sim::spi.end())
        chip->second->select(level == LOW);
}

class Print
{
public:
    virtual ~Print() = default;
    virtual size_t write(uint8_t b) = 0;
    virtual size_t write(const uint8_t *data, size_t size)
    {
        for (size_t i = 0; i < size; i++)
            write(data[i]);
        return size;
    }
    size_t write(const char *text, size_t size) { return write(reinterpret_cast<const uint8_t *>(text), size); }
    virtual void flush() {}

    size_t print(const char *text) { return write(text, strlen(text)); }
    size_t print(const __FlashStringHelper *text) { return print(reinterpret_cast<const char *>(text)); }
    size_t print(long n) { return print(std::to_string(n).c_str()); }
    size_t print(int n) { return print(long(n)); }
    size_t println() { return print("\r\n"); }
};

class Stream : public Print
{
public:
    virtual int available() = 0;
    virtual int read() = 0;
    virtual int peek() = 0;
};

class SerialPort : public Stream
{
public:
    void begin(unsigned long baud)
    {
        sim::serial.baud = uint32_t(baud);
        sim::serial.open = true;
    }
    // Garbles what is still on its way
    void updateBaudRate(unsigned long baud)
    {
        std::fill(sim::serial.speeds.begin() + long(sim::serial.flushed), sim::serial.speeds.end(), 0u);
        sim::serial.baud = uint32_t(baud);
    }
    void flush() override { sim::serial.flushed = sim::serial.speeds.size(); }
    void ignoreFlowControl(bool) {}
    // The core refuses it on a running port
    void setRxBufferSize(size_t size)
    {
        if (!sim::serial.open)
            sim::serial.rxSize = size;
    }
    int available() override { return int(sim::serial.toBoard.size()); }
    int peek() override { return available() ? sim::serial.toBoard.front() : -1; }
    int read() override
    {
        const int b = peek();
        if (b >= 0)
            sim::serial.toBoard.pop_front();
        return b;
    }
    using Print::write;
    size_t write(uint8_t b) override
    {
        sim::serial.fromBoard += char(b);
        sim::serial.wrote = sim::us;
        if (b == '\n')
            sim::serial.speeds.push_back(sim::serial.baud);
        return 1;
    }
};

#if defined(ARDUINO_ARCH_RP2040)
inline SerialPort Serial;
// Raspberry Pi Pico, variants/rpipico/pins_arduino.h
#define PIN_SPI0_MISO 16
#define PIN_SPI0_SS 17
#define PIN_SPI0_SCK 18
#define PIN_SPI0_MOSI 19
#define NUM_DIGITAL_PINS 30
#elif defined(ARDUINO_ARCH_ESP32)
#include "esp32/esp32.h"
#endif

#endif // ARDUINO_H
