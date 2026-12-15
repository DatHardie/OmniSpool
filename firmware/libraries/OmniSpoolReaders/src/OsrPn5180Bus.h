// PN5180 SPI with BUSY (Arduino), data sheet Rev. 4.3 section 11.4
#ifndef OSR_PN5180_BUS_H
#define OSR_PN5180_BUS_H

#include "OsrPn532Bus.h"
#include "OsrPn5180.h"

class OsrPn5180Spi : public OsrPn532Time {
public:
  OsrPn5180Spi(uint8_t ss, int8_t busy, int8_t rst) : ss_(ss), busy_(busy), rst_(rst) {}
  void setPins(uint8_t ss, int8_t busy, int8_t rst) { ss_ = ss; busy_ = busy; rst_ = rst; }

  // RESET_N low >= 10 us, boot 2.5 ms typ (Tables 129, 141)
  // ESP32: delay(n) may end 1 ms early
  bool begin() override {
    pinMode(ss_, OUTPUT);
    digitalWrite(ss_, HIGH);
    if (busy_ >= 0) pinMode(busy_, INPUT);
    if (rst_ < 0) return false;
    pinMode(rst_, OUTPUT);
    digitalWrite(rst_, LOW);
    delayMicroseconds(20);
    digitalWrite(rst_, HIGH);
    delay(4);
    return true;
  }
  // BUSY low, frame, BUSY high, NSS high (section 11.4.1)
  bool write(const uint8_t *frame, uint8_t len) override {
    if (busy_ < 0 || !waitBusy(LOW)) return false;
    open();
    for (uint8_t i = 0; i < len; i++) SPI.transfer(frame[i]);
    const bool taken = waitBusy(HIGH);
    close();
    return taken;
  }
  bool ready() override { return busy_ >= 0 && digitalRead(busy_) == LOW; }
  // Response frame: host clocks 0xFF
  void read(uint8_t *data, uint8_t len) override {
    open();
    for (uint8_t i = 0; i < len; i++) data[i] = SPI.transfer(0xFF);
    waitBusy(HIGH);
    close();
  }

private:
  // BUSY timing not documented: 5 ms, own choice
  bool waitBusy(int level) {
    const uint32_t start = millis();
    while (digitalRead(busy_) != level) {
      if (millis() - start >= 5) return false;
      yield();
    }
    return true;
  }
  void open() {
    SPI.beginTransaction(SPISettings(4000000u, MSBFIRST, SPI_MODE0));
    digitalWrite(ss_, LOW);
  }
  void close() {
    digitalWrite(ss_, HIGH);
    SPI.endTransaction();
  }

  uint8_t ss_;
  int8_t busy_, rst_;
};

#endif
