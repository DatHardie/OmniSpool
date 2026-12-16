// PN5180, NXP data sheet Rev. 4.3; AN12650 Rev. 1.0
#ifndef OSR_PN5180_H
#define OSR_PN5180_H

#include "OsrPn532.h" // OsrFrameBus

// 8-bit AVR: no PN5180 (flash)
#if !defined(__AVR__)

// Frame bus: write = instruction, ready = BUSY low
class OsrPn5180 : public OsrReader {
public:
  explicit OsrPn5180(OsrFrameBus *bus) : bus_(bus) {}
  void setBus(OsrFrameBus *bus) { bus_ = bus; }

  bool begin() override;
  uint8_t version() override { return ver_; }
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
  bool i15() const override { return true; }
  bool i15Field() override;
  OsrStatus i15Frame(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                     uint16_t timeoutMs) override;

private:
  bool send(const uint8_t *frame, uint8_t len, uint16_t ms);
  bool get(const uint8_t *frame, uint8_t len, uint8_t *out, uint8_t outLen, uint16_t ms);
  bool waitIdle(uint16_t ms);
  bool reg(uint8_t op, uint8_t addr, uint32_t value);
  bool readReg(uint8_t addr, uint32_t *value);
  bool configure(uint8_t txConf, uint8_t rxConf);
  OsrStatus xfer(const uint8_t *tx, uint8_t txLen, uint8_t txBits, uint8_t rxAlign, uint8_t *rx,
                 uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs, uint16_t airMs = 11);
  bool selectLevel(uint8_t level, uint8_t buf[9]);

  OsrFrameBus *bus_;
  uint8_t ver_ = 0;
  int8_t collPos_ = -1; // 0-based, incl. RX_BIT_ALIGN; -1 none
};

#endif // __AVR__

#endif
