// CLRC663 register buses (Arduino), data sheet Rev. 5.4 section 8.4
#ifndef OSR_CLRC663_BUS_H
#define OSR_CLRC663_BUS_H

#include "OsrI2cBus.h"

// PDOWN high >= 10 us resets (section 8.9.4)
inline bool osrClrc663Reset(int8_t pdown) {
  if (pdown < 0) return false;
  pinMode(pdown, OUTPUT);
  digitalWrite(pdown, HIGH);
  delayMicroseconds(20);
  digitalWrite(pdown, LOW);
  return true;
}

// Address byte: register in bits 7..1, bit 0 read (Table 19)
class OsrClrc663Spi : public OsrArduinoTime {
public:
  OsrClrc663Spi(uint8_t ss, int8_t pdown) : ss_(ss), pdown_(pdown) {}
  void setPins(uint8_t ss, int8_t pdown) { ss_ = ss; pdown_ = pdown; }
  uint32_t hz = 4000000u; // up to 10 MHz

  bool begin() override {
    pinMode(ss_, OUTPUT);
    digitalWrite(ss_, HIGH);
    return osrClrc663Reset(pdown_);
  }
  void write(uint8_t reg, const uint8_t *data, uint8_t len) override {
    open();
    SPI.transfer((uint8_t)(reg << 1));
    for (uint8_t i = 0; i < len; i++) SPI.transfer(data[i]);
    close();
  }
  // Address repeated per byte, then 0 (Table 17)
  void read(uint8_t reg, uint8_t *data, uint8_t len) override {
    const uint8_t addr = (uint8_t)((reg << 1) | 0x01);
    open();
    SPI.transfer(addr);
    for (uint8_t i = 0; i < len; i++) data[i] = SPI.transfer(i + 1 < len ? addr : 0);
    close();
  }

private:
  void open() {
    SPI.beginTransaction(SPISettings(hz, MSBFIRST, SPI_MODE0));
    digitalWrite(ss_, LOW);
  }
  void close() {
    digitalWrite(ss_, HIGH);
    SPI.endTransaction();
  }

  uint8_t ss_;
  int8_t pdown_;
};

// Same framing as the MFRC522 (section 8.4.4); PDOWN inverted
class OsrClrc663I2c : public OsrI2cBus {
public:
  OsrClrc663I2c(TwoWire &wire, uint8_t addr, int8_t pdown)
      : OsrI2cBus(wire, addr, -1), pdown_(pdown) {}
  void setPins(TwoWire &wire, uint8_t addr, int8_t pdown) {
    OsrI2cBus::setPins(wire, addr, -1);
    pdown_ = pdown;
  }
  bool begin() override { return osrClrc663Reset(pdown_); }

private:
  int8_t pdown_;
};

#endif
