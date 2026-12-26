#ifndef SPI_H
#define SPI_H

#include "Arduino.h"

#define SPI_MODE0 0
#define SPI_MODE1 1

struct SPISettings
{
    SPISettings(uint32_t clock, int, int dataMode) : hz(clock), mode(dataMode) {}
    uint32_t hz;
    int mode;
};

class SPIClass
{
public:
    SPIClass() = default;
    explicit SPIClass(int) {}
    void begin(int = -1, int = -1, int = -1, int = -1) { m_on = true; }
    void end() { m_on = false; }
    void beginTransaction(const SPISettings &settings)
    {
        m_settings = settings;
        m_open = true;
    }
    void endTransaction() { m_open = false; }
    uint8_t transfer(uint8_t mosi)
    {
        if (!m_on || !m_open) {
            sim::errors++;
            return 0xFF;
        }
        sim::us += (8000000u + m_settings.hz - 1) / m_settings.hz;
        uint8_t miso = 0xFF; // nobody drives it
        for (const auto &chip : sim::spi) {
            const sim::Pin &nss = sim::pins[chip.first];
            if (nss.output && nss.level == LOW && chip.second->mode == m_settings.mode
                && m_settings.hz <= chip.second->maxHz)
                miso &= chip.second->transfer(mosi);
        }
        return miso;
    }

private:
    SPISettings m_settings{1000000, MSBFIRST, SPI_MODE0};
    bool m_on = false, m_open = false;
};

inline SPIClass SPI;

#endif // SPI_H
