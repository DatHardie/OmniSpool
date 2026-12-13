// I2C register bus (Arduino), MFRC522 Rev. 3.9 section 8.1.4
#ifndef OSR_I2C_BUS_H
#define OSR_I2C_BUS_H

#include <Wire.h>

#include "OsrSpiBus.h"

class OsrI2cBus : public OsrArduinoTime {
public:
  OsrI2cBus(TwoWire &wire, uint8_t addr, int8_t rst) : wire_(&wire), addr_(addr), rst_(rst) {}
  void setPins(TwoWire &wire, uint8_t addr, int8_t rst) { wire_ = &wire; addr_ = addr; rst_ = rst; }
  uint8_t addr() const { return addr_; }
  int8_t rst() const { return rst_; }

  // Wire begin() with the pins is the caller's job
  bool begin() override { return osrHardReset(rst_); }
  void write(uint8_t reg, const uint8_t *data, uint8_t len) override {
    do {
      const uint8_t n = len < CHUNK ? len : CHUNK;
      wire_->beginTransmission(addr_);
      wire_->write(reg);
      wire_->write(data, n);
      wire_->endTransmission();
      data += n;
      len -= n;
    } while (len);
  }
  // Same register for every byte (FIFO)
  void read(uint8_t reg, uint8_t *data, uint8_t len) override {
    while (len) {
      const uint8_t n = len < CHUNK ? len : CHUNK;
      wire_->beginTransmission(addr_);
      wire_->write(reg);
      wire_->endTransmission(false);
      const uint8_t got = (uint8_t)wire_->requestFrom(addr_, n);
      for (uint8_t i = 0; i < n; i++) data[i] = i < got ? (uint8_t)wire_->read() : 0;
      data += n;
      len -= n;
    }
  }

private:
  static const uint8_t CHUNK = 16; // AVR Wire buffer is 32
  TwoWire *wire_;
  uint8_t addr_;
  int8_t rst_;
};

#endif
