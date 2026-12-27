// CLRC663, MFRC630, MFRC631: NXP data sheet Rev. 5.4
#ifndef OSR_CLRC663_H
#define OSR_CLRC663_H

#include "OsrFrameReader.h"

// 8-bit AVR: no CLRC663 (flash)
#if !defined(__AVR__)

class OsrClrc663 : public OsrFrameReader<OsrClrc663> {
  friend class OsrFrameReader<OsrClrc663>;

public:
  explicit OsrClrc663(OsrRegBus *bus) : bus_(bus) {}
  void setBus(OsrRegBus *bus) { bus_ = bus; }
  uint32_t now() override { return bus_->ms(); }

  bool begin() override;
  uint8_t version() override;
  uint8_t raw() const override { return OSR_RAW_BITS | OSR_RAW_NOCRC; }
  void field(bool on) override;
  bool fieldIsOn() override;
  bool mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) override;
  void mfcStop() override;
  // Not on MFRC630 and MFRC631
  bool i15() const override { return product_ == 0x01; }
  bool i15Field() override;
  bool i15Collisions() const override { return false; } // CollLevel off
  OsrStatus i15Frame(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                     uint16_t timeoutMs) override {
    return i15Transceive(tx, txLen, rx, rxLen, timeoutMs);
  }

  // Product ID: 01h CLRC663, 80h MFRC630, C0h MFRC631
  uint8_t product() const { return product_; }

private:
  uint8_t reg(uint8_t r);
  void reg(uint8_t r, uint8_t v);
  bool knownVersion();
  bool command(uint8_t cmd, const uint8_t *fifo, uint8_t len, uint16_t ms);
  bool configure(uint8_t protocol, const uint8_t antenna[18]);
  bool configured();
  bool holds(uint8_t r, uint8_t v) { return reg(r) == v || reg(r) == v; }
  void timeout(uint16_t ms);
  OsrStatus xfer(const uint8_t *tx, uint8_t txLen, uint8_t txBits, uint8_t *rx,
                 uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs, uint16_t airMs = 11);

  OsrRegBus *bus_;
  const uint8_t *antenna_ = nullptr;
  uint8_t product_ = 0;
  uint8_t fatal_ = 0x6A; // Error bits that spoil an answer
};

#endif // __AVR__

#endif
