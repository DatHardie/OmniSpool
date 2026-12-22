// CLRC663 family (CLRC663, MFRC630, MFRC631), NXP data sheet Rev. 5.4
#ifndef OSR_CLRC663_H
#define OSR_CLRC663_H

#include "OsrReader.h"

// 8-bit AVR: no CLRC663 (flash)
#if !defined(__AVR__)

class OsrClrc663 : public OsrReader {
public:
  explicit OsrClrc663(OsrRegBus *bus) : bus_(bus) {}
  void setBus(OsrRegBus *bus) { bus_ = bus; }

  bool begin() override;
  uint8_t version() override;
  // Raw frames not tested on hardware yet
  uint8_t raw() const override { return 0; }
  void field(bool on) override;
  bool fieldIsOn() override;
  bool wakeup(OsrTag &tag) override;
  void halt() override;
  OsrStatus transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc, uint8_t *rx,
                       uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs) override;
  bool mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) override;
  void mfcStop() override;
  // An NTAG disturbs the receiver while it programs
  bool ulWrite(uint8_t page, const uint8_t data[4]) override;
  // Not on MFRC630 and MFRC631
  bool i15() const override { return product_ == 0x01; }
  bool i15Field() override;
  OsrStatus i15Frame(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                     uint16_t timeoutMs) override;

  // EEPROM product ID: 01h CLRC663, 80h MFRC630, C0h MFRC631
  uint8_t product() const { return product_; }

private:
  uint8_t reg(uint8_t r);
  void reg(uint8_t r, uint8_t v);
  bool knownVersion();
  bool command(uint8_t cmd, const uint8_t *fifo, uint8_t len, uint16_t ms);
  bool configure(uint8_t protocol, const uint8_t antenna[18]);
  void timeout(uint16_t ms);
  OsrStatus xfer(const uint8_t *tx, uint8_t txLen, uint8_t txBits, uint8_t rxAlign, uint8_t *rx,
                 uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs, uint16_t airMs = 11);
  bool selectLevel(uint8_t level, uint8_t buf[9]);

  OsrRegBus *bus_;
  uint8_t product_ = 0;
};

#endif // __AVR__

#endif
