// SPI register bus (Arduino), MFRC522 Rev. 3.9 section 8.1.2
#ifndef OSR_SPI_BUS_H
#define OSR_SPI_BUS_H

#include <Arduino.h>
#include <SPI.h>

#include "OsrReader.h"

// Hard reset if the chip is powered down
inline bool osrHardReset(int8_t rst) {
  if (rst < 0) return false;
  pinMode(rst, INPUT);
  if (digitalRead(rst) != LOW) {
#if defined(ESP8266)
    if (rst == 16) { // GPIO16 has no pull-up
      digitalWrite(rst, HIGH);
      pinMode(rst, OUTPUT);
      return false;
    }
#endif
    pinMode(rst, INPUT_PULLUP); // keeps the chip on, no floating
    return false;
  }
  pinMode(rst, OUTPUT);
  digitalWrite(rst, LOW);
  delayMicroseconds(2);
  digitalWrite(rst, HIGH);
  delay(50);
  return true;
}

class OsrArduinoTime : public OsrRegBus {
public:
  uint32_t ms() override { return millis(); }
  void sleep(uint16_t ms) override {
    if (ms) delay(ms);
    else yield();
  }
};

class OsrSpiBus : public OsrArduinoTime {
public:
  OsrSpiBus(uint8_t ss, int8_t rst) : ss_(ss), rst_(rst) {}
  void setPins(uint8_t ss, int8_t rst) { ss_ = ss; rst_ = rst; }
  uint8_t ss() const { return ss_; }
  int8_t rst() const { return rst_; }

  bool begin() override {
    pinMode(ss_, OUTPUT);
    digitalWrite(ss_, HIGH);
    return osrHardReset(rst_);
  }
  void write(uint8_t reg, const uint8_t *data, uint8_t len) override {
    open();
    SPI.transfer((uint8_t)((reg << 1) & 0x7E));
    for (uint8_t i = 0; i < len; i++) SPI.transfer(data[i]);
    close();
  }
  // Address repeated per byte, then 0
  void read(uint8_t reg, uint8_t *data, uint8_t len) override {
    const uint8_t addr = (uint8_t)(0x80 | (reg << 1));
    open();
    SPI.transfer(addr);
    for (uint8_t i = 0; i < len; i++) data[i] = SPI.transfer(i + 1 < len ? addr : 0);
    close();
  }

private:
  void open() {
    SPI.beginTransaction(SPISettings(4000000u, MSBFIRST, SPI_MODE0));
    digitalWrite(ss_, LOW);
  }
  void close() {
    digitalWrite(ss_, HIGH);
    SPI.endTransaction();
  }

  uint8_t ss_;
  int8_t rst_;
};

#endif
