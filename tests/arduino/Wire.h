#ifndef WIRE_H
#define WIRE_H

#include "Arduino.h"

// As the RP2040 core: long reads give nothing
class TwoWire : public Stream
{
public:
    TwoWire(int sda, int scl) : m_sda(sda), m_scl(scl) {}

    bool begin()
    {
        m_on = true;
        return true;
    }
    bool begin(int sda, int scl)
    {
        setSDA(sda);
        setSCL(scl);
        return begin();
    }
    void end() { m_on = false; }
    bool setSDA(int pin) { return setPin(&m_sda, pin); }
    bool setSCL(int pin) { return setPin(&m_scl, pin); }
    void setClock(uint32_t hz) { m_hz = hz; }

    void beginTransmission(uint8_t address)
    {
        m_address = address;
        m_tx.clear();
    }
    using Print::write;
    size_t write(uint8_t b) override
    {
        if (!m_on || m_tx.size() >= sim::wireBuffer)
            return 0;
        m_tx.push_back(b);
        return 1;
    }
    size_t write(const uint8_t *data, size_t size) override
    {
        size_t n = 0;
        while (n < size && write(data[n]))
            n++;
        return n;
    }
    uint8_t endTransmission(bool = true)
    {
        sim::I2cChip *chip = find(m_address, m_tx.size());
        return chip && chip->write(m_tx) ? 0 : 2; // address NACK
    }
    size_t requestFrom(uint8_t address, size_t count, bool = true)
    {
        m_rx.clear();
        if (!count || count > sim::wireBuffer)
            return 0;
        if (sim::I2cChip *chip = find(address, count)) {
            const sim::Bytes data = chip->read(count);
            m_rx.assign(data.begin(), data.end());
        }
        return m_rx.size();
    }
    int available() override { return int(m_rx.size()); }
    int peek() override { return m_rx.empty() ? -1 : m_rx.front(); }
    int read() override
    {
        const int b = peek();
        if (b >= 0)
            m_rx.pop_front();
        return b;
    }

private:
    bool setPin(int *pin, int value)
    {
        // The core stops: bus running, or other pins
#if defined(ARDUINO_ARCH_RP2040)
        if (*pin != value && (m_on || value % 4 != *pin % 4))
            sim::errors++;
#endif
        *pin = value;
        return true;
    }
    sim::I2cChip *find(uint8_t address, size_t bytes)
    {
        if (!m_on)
            return nullptr;
        sim::us += (bytes + 1) * 9000000u / m_hz;
        const auto it = sim::i2c.find({m_sda, address});
        return it != sim::i2c.end() && m_hz <= it->second->maxHz && m_scl == m_sda + 1 ? it->second : nullptr;
    }

    int m_sda, m_scl;
    bool m_on = false;
    uint32_t m_hz = 100000;
    uint8_t m_address = 0;
    sim::Bytes m_tx;
    std::deque<uint8_t> m_rx;
};

#if defined(ARDUINO_ARCH_RP2040)
inline TwoWire Wire(4, 5), Wire1(26, 27);
#else
inline TwoWire Wire(21, 22);
#endif

#endif // WIRE_H
