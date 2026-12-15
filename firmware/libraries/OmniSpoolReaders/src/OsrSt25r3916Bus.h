// ST25R3916 on SPI and I2C (Arduino), DS12484 4.3
#ifndef OSR_ST25R3916_BUS_H
#define OSR_ST25R3916_BUS_H

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

#include "OsrSt25r3916.h"

#if !defined(__AVR__)

class OsrSt25rArduino : public OsrSt25rBus {
public:
  uint32_t ms() override { return millis(); }
  void sleep(uint16_t ms) override {
    if (ms) delay(ms);
    else yield();
  }
  int8_t irq() override { return irq_ < 0 ? -1 : digitalRead(irq_) == HIGH ? 1 : 0; }

protected:
  void irqPin() {
    if (irq_ >= 0) pinMode(irq_, INPUT);
  }
  int8_t irq_ = -1;
};

// SPI mode 1; first byte selects (Table 11)
class OsrSt25rSpi : public OsrSt25rArduino {
public:
  OsrSt25rSpi(uint8_t ss, int8_t irq) : ss_(ss) { irq_ = irq; }
  void setPins(uint8_t ss, int8_t irq) { ss_ = ss; irq_ = irq; }
  bool i2c() const override { return false; }

  // No reset pin on this chip
  bool begin() override {
    pinMode(ss_, OUTPUT);
    digitalWrite(ss_, HIGH);
    irqPin();
    return false;
  }
  void write(uint8_t reg, const uint8_t *data, uint8_t len) override {
    open();
    first(reg, false);
    for (uint8_t i = 0; i < len; i++) SPI.transfer(data[i]);
    close();
  }
  void read(uint8_t reg, uint8_t *data, uint8_t len) override {
    open();
    first(reg, true);
    for (uint8_t i = 0; i < len; i++) data[i] = SPI.transfer(0);
    close();
  }

private:
  // 40h-7Fh: space B behind FBh
  void first(uint8_t reg, bool rd) {
    if (reg >= 0x40 && reg < 0x80) {
      SPI.transfer(0xFB);
      SPI.transfer((uint8_t)((rd ? 0x40 : 0x00) | (reg & 0x3F)));
    } else {
      SPI.transfer(reg < 0x40 && rd ? (uint8_t)(0x40 | reg) : reg);
    }
  }
  void open() {
    SPI.beginTransaction(SPISettings(4000000u, MSBFIRST, SPI_MODE1));
    digitalWrite(ss_, LOW);
  }
  void close() {
    digitalWrite(ss_, HIGH);
    SPI.endTransaction();
  }

  uint8_t ss_;
};

// Address 50h; reads with repeated start (Fig. 22)
class OsrSt25rI2c : public OsrSt25rArduino {
public:
  static const uint8_t ADDR = 0x50;
  OsrSt25rI2c(TwoWire &wire, int8_t irq) : wire_(&wire) { irq_ = irq; }
  void setPins(TwoWire &wire, int8_t irq) { wire_ = &wire; irq_ = irq; }
  bool i2c() const override { return true; }

  // Wire begin() is the caller's job
  bool begin() override {
    irqPin();
    return false;
  }
  // Long FIFO loads continue in a new frame
  void write(uint8_t reg, const uint8_t *data, uint8_t len) override {
    do {
      const uint8_t n = len < CHUNK ? len : CHUNK;
      wire_->beginTransmission(ADDR);
      first(reg, false);
      if (n) wire_->write(data, n);
      wire_->endTransmission();
      data += n;
      len -= n;
    } while (len);
  }
  // Failed reads give 0: no chip found
  void read(uint8_t reg, uint8_t *data, uint8_t len) override {
    while (len) {
      const uint8_t n = len < CHUNK ? len : CHUNK;
      wire_->beginTransmission(ADDR);
      first(reg, true);
      wire_->endTransmission(false);
      const uint8_t got = (uint8_t)wire_->requestFrom(ADDR, n);
      for (uint8_t i = 0; i < n; i++) data[i] = i < got ? (uint8_t)wire_->read() : 0;
      if (reg < 0x80) reg = (uint8_t)(reg + n); // registers count on
      data += n;
      len -= n;
    }
  }

private:
  void first(uint8_t reg, bool rd) {
    if (reg >= 0x40 && reg < 0x80) {
      wire_->write((uint8_t)0xFB);
      wire_->write((uint8_t)((rd ? 0x40 : 0x00) | (reg & 0x3F)));
    } else {
      wire_->write(reg < 0x40 && rd ? (uint8_t)(0x40 | reg) : reg);
    }
  }

  static const uint8_t CHUNK = 30; // Wire buffers hold 32
  TwoWire *wire_;
};

#endif // __AVR__

#endif
