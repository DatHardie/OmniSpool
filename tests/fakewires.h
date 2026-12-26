// Chip models on the simulated board's wires
// Decoding of SPI and I2C per data sheet
#ifndef FAKEWIRES_H
#define FAKEWIRES_H

#include "arduino/sim.h"
#include "fakeclrc663.h"
#include "fakepn5180.h"
#include "fakepn532.h"
#include "fakepn71xx.h"
#include "fakerc522.h"
#include "fakest25r3916.h"

namespace fake {

// Address byte: MFRC522 8.1.2.3, CLRC663 Table 19
template <class Bus, bool ReadIsBit7>
class RegisterSpi : public sim::SpiChip
{
public:
    RegisterSpi() { maxHz = 10000000; } // both chips
    Bus bus;
    void select(bool on) override { m_first = on; }
    uint8_t transfer(uint8_t mosi) override
    {
        bus.now = sim::ms();
        const uint8_t before = std::exchange(m_address, m_first || m_read ? mosi : m_address);
        if (m_first) {
            m_first = false;
            m_read = mosi & (ReadIsBit7 ? 0x80 : 0x01);
            return 0;
        }
        uint8_t miso = 0;
        if (m_read) // each address byte answers one later
            bus.read(reg(before), &miso, 1);
        else
            bus.write(reg(before), &mosi, 1);
        return miso;
    }

private:
    static uint8_t reg(uint8_t address) { return uint8_t(address >> 1) & (ReadIsBit7 ? 0x3F : 0x7F); }
    bool m_first = false, m_read = false;
    uint8_t m_address = 0;
};
class Rc522Spi : public RegisterSpi<Rc522Bus, true>
{
public:
    // NRSTPD: low is off; pullUp: on the module
    void connect(int rst, bool pullUp)
    {
        m_rst = rst;
        if (pullUp)
            sim::pins[rst].chip = [] { return 1; };
        sim::pins[rst].changed = [this](int level) {
            if (level)
                bus.chip.write(0x01, 0x0F); // resets it
        };
    }
    uint8_t transfer(uint8_t mosi) override
    {
        return m_rst >= 0 && !sim::level(m_rst) ? 0xFF : RegisterSpi::transfer(mosi);
    }

private:
    int m_rst = -1; // not connected
};
using Clrc663Spi = RegisterSpi<Clrc663Bus, false>;

// Register first; it stays for all bytes
template <class Bus>
class RegisterI2c : public sim::I2cChip
{
public:
    Bus bus;
    bool write(const sim::Bytes &data) override
    {
        bus.now = sim::ms();
        if (data.empty())
            return true;
        m_reg = data[0];
        for (size_t i = 1; i < data.size(); i++)
            bus.write(m_reg, &data[i], 1);
        return true;
    }
    sim::Bytes read(size_t count) override
    {
        bus.now = sim::ms();
        sim::Bytes out(count);
        for (uint8_t &b : out)
            bus.read(m_reg, &b, 1);
        return out;
    }

private:
    uint8_t m_reg = 0;
};

// UM0701-02 6.2.4: status byte before each answer
class Pn532I2c : public sim::I2cChip
{
public:
    Pn532Bus bus;
    bool write(const sim::Bytes &data) override
    {
        bus.now = sim::ms();
        return bus.write(data.data(), uint8_t(data.size()));
    }
    sim::Bytes read(size_t count) override
    {
        bus.now = sim::ms();
        sim::Bytes out(count);
        out[0] = bus.ready() ? 0x01 : 0x00;
        if (count > 1 && out[0])
            bus.read(out.data() + 1, uint8_t(count - 1));
        return out;
    }
};

// UM0701-02 6.2.5: least significant bit first
class Pn532Spi : public sim::SpiChip
{
public:
    Pn532Spi() { maxHz = 5000000; } // PN532/C1 Rev 3.6, SPI interface
    Pn532Bus bus;
    void select(bool on) override
    {
        bus.now = sim::ms();
        if (on) {
            m_since = sim::us;
            m_op = 0;
            m_data.clear();
        } else if (m_op == 0x01 && m_awake) {
            bus.write(m_data.data(), uint8_t(m_data.size()));
        }
    }
    uint8_t transfer(uint8_t mosi) override
    {
        mosi = reversed(mosi);
        if (!m_op) {
            m_op = mosi;
            m_awake = m_awake || sim::us - m_since >= 2000; // T_osc_start, max. 2 ms
            if (m_op == 0x03 && m_awake) {
                m_data.resize(255);
                bus.read(m_data.data(), 255);
            }
            return 0xFF;
        }
        if (m_op == 0x01) {
            m_data.push_back(mosi);
            return 0xFF;
        }
        if (m_op == 0x02)
            return reversed(m_awake && bus.ready() ? 0x01 : 0x00);
        if (m_op != 0x03 || m_data.empty())
            return 0xFF;
        const uint8_t b = m_data.front();
        m_data.erase(m_data.begin());
        return reversed(b);
    }

private:
    static uint8_t reversed(uint8_t b)
    {
        uint8_t out = 0;
        for (int i = 0; i < 8; i++)
            out |= uint8_t((b >> i & 1) << (7 - i));
        return out;
    }
    uint64_t m_since = 0;
    uint8_t m_op = 0;
    bool m_awake = false; // power down after the start
    Bytes m_data;
};

// Data sheet 11.4.1: BUSY rises with the frame
class Pn5180Spi : public sim::SpiChip
{
public:
    Pn5180Spi() { maxHz = 7000000; }
    Pn5180Bus bus;
    int cutFrames = 0; // NSS went up before BUSY

    void connect(int busy, int rst)
    {
        sim::pins[busy].chip = [this] { return isBusy(); };
        sim::pins[rst].changed = [this](int level) { bus.resets += level; };
    }
    void select(bool on) override
    {
        bus.now = sim::ms();
        if (on) {
            m_data.clear();
            m_risen = false;
        } else if (!m_data.empty()) {
            cutFrames += !m_risen;
            if (!m_answer && bus.write(m_data.data(), uint8_t(m_data.size())))
                m_answer = m_data[0] == 0x04 || m_data[0] == 0x07 || m_data[0] == 0x0A || m_data[0] == 0x0C;
            else
                m_answer = false;
            m_out.clear();
            m_data.clear();
        }
    }
    uint8_t transfer(uint8_t mosi) override
    {
        if (m_answer && m_data.empty()) {
            m_out.resize(255);
            bus.read(m_out.data(), 255);
        }
        m_data.push_back(mosi);
        return m_answer && m_data.size() <= m_out.size() ? m_out[m_data.size() - 1] : 0xFF;
    }

private:
    bool isBusy()
    {
        bus.now = sim::ms();
        if (m_data.empty())
            return !bus.ready();
        m_risen = true;
        return true;
    }
    Bytes m_data, m_out;
    bool m_answer = false; // the next frame reads
    bool m_risen = false;
};

// IRQ line and VEN pin of NCI chips
class Pn71xxPins
{
public:
    Pn71xxBus bus;
    void connect(int irq, int ven)
    {
        sim::pins[irq].chip = [this] {
            bus.now = sim::ms();
            return int(bus.ready());
        };
        sim::pins[ven].changed = [this](int level) {
            if (level)
                bus.chip.hardReset();
        };
    }
};

class Pn71xxI2c : public Pn71xxPins, public sim::I2cChip
{
public:
    bool write(const sim::Bytes &data) override
    {
        bus.now = sim::ms();
        return bus.write(data.data(), uint8_t(data.size()));
    }
    sim::Bytes read(size_t count) override
    {
        sim::Bytes out(count);
        bus.read(out.data(), uint8_t(count));
        return out;
    }
};

// UM11495 4.3: direction byte, one packet per NSS
class Pn71xxSpi : public Pn71xxPins, public sim::SpiChip
{
public:
    Pn71xxSpi() { maxHz = 1000000000 / 142; } // ns, PN7160_PN7161 Rev 4.2 Table 42
    int cutPackets = 0; // NSS went up inside a packet

    void select(bool on) override
    {
        bus.now = sim::ms();
        if (on) {
            m_direction = -1;
            m_data.clear();
            return;
        }
        if (m_direction == 0x7F && m_taken)
            bus.write(m_data.data(), uint8_t(m_data.size()));
        if (m_direction == 0xFF && !m_data.empty()) {
            const size_t size = m_data.size() < 3 ? 3 : size_t(3 + m_data[2]);
            cutPackets += m_data.size() != size;
            while (m_data.size() < size)
                next();
        }
    }
    uint8_t transfer(uint8_t mosi) override
    {
        if (m_direction < 0) {
            m_direction = mosi;
            m_taken = !bus.nackWrites;
            if (mosi == 0x7F && !m_taken)
                bus.nackWrites--;
            return m_taken ? 0xFF : 0x00;
        }
        if (m_direction == 0x7F)
            m_data.push_back(mosi);
        return m_direction == 0xFF ? next() : 0xFF;
    }

private:
    uint8_t next()
    {
        uint8_t b = 0;
        bus.read(&b, 1);
        m_data.push_back(b);
        return b;
    }
    int m_direction = -1;
    bool m_taken = false;
    Bytes m_data;
};

// DS12484 Table 11: the first byte selects
class St25rFrame
{
public:
    St25rBus bus;
    void connect(int irq)
    {
        bus.lineWired = true;
        sim::pins[irq].chip = [this] {
            bus.now = sim::ms();
            return int(bus.irq());
        };
    }

protected:
    void start()
    {
        bus.now = sim::ms();
        m_known = m_spaceB = m_read = false;
        m_data.clear();
    }
    void take(uint8_t b)
    {
        if (m_known) {
            m_data.push_back(b);
        } else if (!m_spaceB && b == 0xFB) {
            m_spaceB = true;
        } else {
            m_known = true;
            m_read = b == 0x9F || (b < 0x80 && (b & 0x40));
            m_reg = m_spaceB ? uint8_t(0x40 | (b & 0x3F)) : b < 0x80 ? uint8_t(b & 0x3F) : b;
        }
    }
    uint8_t give()
    {
        uint8_t b = 0;
        bus.read(m_reg, &b, 1);
        if (m_reg < 0x80)
            m_reg++;
        return b;
    }
    void stop()
    {
        if (m_known && !m_read)
            bus.write(m_reg, m_data.data(), uint8_t(m_data.size()));
        m_known = false;
    }
    bool m_known = false, m_spaceB = false, m_read = false;
    uint8_t m_reg = 0;
    Bytes m_data;
};

class St25rSpi : public St25rFrame, public sim::SpiChip
{
public:
    St25rSpi()
    {
        mode = 1;
        maxHz = 10000000;
    }
    void select(bool on) override { on ? start() : stop(); }
    uint8_t transfer(uint8_t mosi) override
    {
        if (m_known && m_read)
            return give();
        take(mosi);
        return 0;
    }
};

class St25rI2c : public St25rFrame, public sim::I2cChip
{
public:
    St25rI2c() { bus.onI2c = true; }
    bool write(const sim::Bytes &data) override
    {
        start();
        for (uint8_t b : data)
            take(b);
        const bool reads = m_read;
        stop();
        m_read = reads;
        return true;
    }
    sim::Bytes read(size_t count) override
    {
        bus.now = sim::ms();
        sim::Bytes out(count);
        for (uint8_t &b : out)
            b = m_read ? give() : 0;
        return out;
    }
};

} // namespace fake

#endif // FAKEWIRES_H
