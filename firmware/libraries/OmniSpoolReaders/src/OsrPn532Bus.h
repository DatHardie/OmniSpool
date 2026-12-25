// PN532 host links (Arduino), UM0701-02 6.2.4 and 6.2.5
#ifndef OSR_PN532_BUS_H
#define OSR_PN532_BUS_H

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

#include "OsrPn532.h"

// RSTPD_N pulse; reset takes up to 2 ms (DS Table 318)
inline bool osrPn532Reset(int8_t rst) {
  if (rst < 0) return false;
  pinMode(rst, OUTPUT);
  digitalWrite(rst, LOW);
  delayMicroseconds(10);
  digitalWrite(rst, HIGH);
  delay(10); // plus firmware start, not documented
  return true;
}

class OsrPn532Time : public OsrFrameBus {
public:
  uint32_t ms() override { return millis(); }
  void sleep(uint16_t ms) override {
    if (ms) delay(ms);
    else yield();
  }
};

// Address 0x24; the chip stretches SCL while waking
class OsrPn532I2c : public OsrPn532Time {
public:
  OsrPn532I2c(TwoWire &wire, int8_t rst) : wire_(&wire), rst_(rst) {}
  void setPins(TwoWire &wire, int8_t rst) { wire_ = &wire; rst_ = rst; }
  static const uint8_t ADDR = 0x24;

  // Wire begin() with the pins is the caller's job
  bool begin() override { return osrPn532Reset(rst_); }
  bool write(const uint8_t *frame, uint8_t len) override {
#if defined(ARDUINO_ARCH_SAM)
    if (len > BUFFER_LENGTH) return false; // Wire would cut it
#endif
    wire_->beginTransmission(ADDR);
    wire_->write(frame, len);
    return wire_->endTransmission() == 0;
  }
  // Every read starts with the status byte
  bool ready() override {
    if (wire_->requestFrom(ADDR, (uint8_t)1) != 1) return false;
    return wire_->read() & 0x01;
  }
  void read(uint8_t *data, uint8_t len) override {
    const uint8_t got = (uint8_t)wire_->requestFrom(ADDR, (uint8_t)(len + 1));
    if (got) wire_->read(); // status byte
    for (uint8_t i = 0; i < len; i++) data[i] = i + 1 < got ? (uint8_t)wire_->read() : 0;
  }

private:
  TwoWire *wire_;
  int8_t rst_;
};

// LSB first: bytes reversed, MSB first works on every core
class OsrPn532Spi : public OsrPn532Time {
public:
  OsrPn532Spi(uint8_t ss, int8_t rst) : ss_(ss), rst_(rst) {}
  void setPins(uint8_t ss, int8_t rst) { ss_ = ss; rst_ = rst; }

  bool begin() override {
    pinMode(ss_, OUTPUT);
    digitalWrite(ss_, HIGH);
    wake_ = true;
    return osrPn532Reset(rst_);
  }
  bool write(const uint8_t *frame, uint8_t len) override {
    open();
    if (wake_) delay(2); // NSS low >= T_osc_start (UM 6.3.4.1)
    SPI.transfer(rev(0x01)); // DW
    for (uint8_t i = 0; i < len; i++) SPI.transfer(rev(frame[i]));
    close();
    return true;
  }
  bool ready() override {
    open();
    SPI.transfer(rev(0x02)); // SR
    const uint8_t s = rev(SPI.transfer(0));
    close();
    if (s & 0x01) wake_ = false; // awake: answers came
    return s & 0x01;
  }
  void read(uint8_t *data, uint8_t len) override {
    open();
    SPI.transfer(rev(0x03)); // DR
    for (uint8_t i = 0; i < len; i++) data[i] = rev(SPI.transfer(0));
    close();
  }

private:
  static uint8_t rev(uint8_t b) {
    b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
    b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
    return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
  }
  void open() {
    SPI.beginTransaction(SPISettings(1000000u, MSBFIRST, SPI_MODE0));
    digitalWrite(ss_, LOW);
  }
  void close() {
    digitalWrite(ss_, HIGH);
    SPI.endTransaction();
  }

  uint8_t ss_;
  int8_t rst_;
  bool wake_ = true;
};

#endif
