// PN71xx I2C and SPI (Arduino): UM10936, UM11495
#ifndef OSR_PN71XX_BUS_H
#define OSR_PN71XX_BUS_H

#include "OsrPn532Bus.h"
#include "OsrPn71xx.h"

// VEN pulse, boot 2.5 ms (data sheets)
inline bool osrPn71xxReset(int8_t irq, int8_t ven) {
  if (irq >= 0) pinMode(irq, INPUT);
  if (ven < 0) return false;
  pinMode(ven, OUTPUT);
  digitalWrite(ven, LOW);
  delay(1);
  digitalWrite(ven, HIGH);
  delay(4); // may end 1 ms early
  return true;
}

// Address 01010xx; IRQ high: a packet waits
class OsrPn71xxI2c : public OsrPn532Time {
public:
  OsrPn71xxI2c(TwoWire &wire, uint8_t addr, int8_t irq, int8_t ven)
      : wire_(&wire), addr_(addr), irq_(irq), ven_(ven) {}
  void setPins(TwoWire &wire, uint8_t addr, int8_t irq, int8_t ven) {
    wire_ = &wire;
    addr_ = addr;
    irq_ = irq;
    ven_ = ven;
  }

  bool begin() override { return osrPn71xxReset(irq_, ven_); }
  // One packet in one transfer; false on NACK
  bool write(const uint8_t *frame, uint8_t len) override {
    wire_->beginTransmission(addr_);
    const size_t n = wire_->write(frame, len);
    return wire_->endTransmission() == 0 && n == len;
  }
  bool ready() override { return irq_ >= 0 && digitalRead(irq_) == HIGH; }
  // Failed reads give FF (RFU type)
  void read(uint8_t *data, uint8_t len) override {
    while (len) {
      const uint8_t n = len < CHUNK ? len : CHUNK;
      const uint8_t got = (uint8_t)wire_->requestFrom(addr_, n);
      for (uint8_t i = 0; i < n; i++) data[i] = i < got ? (uint8_t)wire_->read() : 0xFF;
      data += n;
      len = (uint8_t)(len - n);
    }
  }

private:
  static const uint8_t CHUNK = 32; // smallest Wire buffer
  TwoWire *wire_;
  uint8_t addr_;
  int8_t irq_, ven_;
};

// PN7160B: direction byte first (UM11495 Table 7)
class OsrPn71xxSpi : public OsrPn532Time {
public:
  OsrPn71xxSpi(uint8_t ss, int8_t irq, int8_t ven) : ss_(ss), irq_(irq), ven_(ven) {}
  void setPins(uint8_t ss, int8_t irq, int8_t ven) { ss_ = ss; irq_ = irq; ven_ = ven; }

  bool begin() override {
    if (left_) close();
    left_ = 0;
    pinMode(ss_, OUTPUT);
    digitalWrite(ss_, HIGH);
    return osrPn71xxReset(irq_, ven_);
  }
  // False: MISO not FFh (UM11495 4.3.3)
  bool write(const uint8_t *frame, uint8_t len) override {
    if (left_) close();
    left_ = 0;
    open();
    const bool taken = SPI.transfer(0x7F) == 0xFF; // bit 7 = 0: write
    for (uint8_t i = 0; i < len; i++) SPI.transfer(frame[i]);
    close();
    return taken;
  }
  bool ready() override { return irq_ >= 0 && digitalRead(irq_) == HIGH; }
  // Payload with NSS still low (UM11495 4.3.5)
  void read(uint8_t *data, uint8_t len) override {
    const bool header = !left_;
    if (header) {
      open();
      SPI.transfer(0xFF); // read
    }
    for (uint8_t i = 0; i < len; i++) data[i] = SPI.transfer(0xFF);
    if (header) // FF FF FF: no packet, no payload
      left_ = len == 3 && !(data[0] == 0xFF && data[1] == 0xFF && data[2] == 0xFF) ? data[2] : 0;
    else
      left_ = (uint8_t)(left_ > len ? left_ - len : 0);
    if (!left_) close();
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
  int8_t irq_, ven_;
  uint8_t left_ = 0; // payload bytes of the open read
};

#endif
