// MFRC522 and compatibles (WS1850S, FM17522), NXP MFRC522 Rev. 3.9
#ifndef OSR_MFRC522_H
#define OSR_MFRC522_H

#include "OsrReader.h"

class OsrMfrc522 : public OsrReader {
public:
  explicit OsrMfrc522(OsrRegBus *bus) : bus_(bus) {}
  void setBus(OsrRegBus *bus) { bus_ = bus; }

  bool begin() override;
  uint8_t version() override;
  uint8_t raw() const override { return OSR_RAW_BITS | OSR_RAW_NOCRC; }
  void field(bool on) override;
  bool fieldIsOn() override;
  bool wakeup(OsrTag &tag) override;
  void halt() override;
  OsrStatus transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc, uint8_t *rx,
                       uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs) override;
  bool mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) override;
  void mfcStop() override;

private:
  uint8_t reg(uint8_t r);
  void reg(uint8_t r, uint8_t v);
  bool run(uint8_t cmd, const uint8_t *tx, uint8_t txLen, uint8_t framing, uint8_t waitIrq,
           uint16_t timeoutMs);
  OsrStatus xfer(const uint8_t *tx, uint8_t txLen, uint8_t txBits, uint8_t rxAlign, uint8_t *rx,
                 uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs);
  bool selectLevel(uint8_t level, uint8_t buf[9]);

  OsrRegBus *bus_;
};

#endif
