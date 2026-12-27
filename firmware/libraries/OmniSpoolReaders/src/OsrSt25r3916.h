// ST25R3916 (DS12484 Rev 8), ST25R3916B (DS13541 Rev 11)
#ifndef OSR_ST25R3916_H
#define OSR_ST25R3916_H

#include "OsrCrypto1.h"
#include "OsrReader.h"

// 8-bit AVR: no ST25R3916 (flash)
#if !defined(__AVR__)

// reg 00h-3Fh space A
// 80h FIFO load, 9Fh FIFO read
// C0h-FBh direct command (len 0), FCh test access
class OsrSt25rBus : public OsrRegBus {
public:
  virtual bool i2c() const = 0;
  // IRQ line: 1, 0, -1 not wired
  virtual int8_t irq() = 0;
};

class OsrSt25r3916 : public OsrReader {
public:
  explicit OsrSt25r3916(OsrSt25rBus *bus) : bus_(bus) {}
  void setBus(OsrSt25rBus *bus) { bus_ = bus; }
  uint32_t now() override { return bus_->ms(); }

  bool begin() override;
  // IC identity: 2Ah ST25R3916, 31h ST25R3916B
  uint8_t version() override { return id_; }
  // Raw frames not tested on hardware yet
  uint8_t raw() const override { return 0; }
  void field(bool on) override;
  bool fieldIsOn() override;
  bool wakeup(OsrTag &tag) override;
  void halt() override;
  OsrStatus transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc, uint8_t *rx,
                       uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs) override;
  bool mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) override;
  void mfcStop() override { crypto_ = false; }

  bool isB() const { return (id_ >> 3) == 0x06; }

private:
  uint8_t reg(uint8_t r);
  void reg(uint8_t r, uint8_t v);
  void cmd(uint8_t c) { bus_->write(c, nullptr, 0); }
  uint32_t status();
  uint16_t fifoCount(uint8_t *flags);
  // bits: FIFO bits; rxPar: chip checks parity
  OsrStatus xfer(const uint8_t *fifo, uint16_t bits, uint8_t isoA, uint8_t direct, bool rxPar,
                 uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs);
  // Frame with parity bits from the host
  OsrStatus stream(const uint8_t *data, const uint8_t *par, uint8_t len, uint8_t lastBits,
                   bool rxPar, uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs);
  bool selectLevel(uint8_t level, uint8_t buf[9]);

  OsrSt25rBus *bus_;
  OsrCrypto1 c1_;
  uint32_t seed_ = 0;
  uint8_t id_ = 0;
  bool crypto_ = false; // Crypto1 session with the tag
};

#endif // __AVR__

#endif
