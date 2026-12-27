// PN532: NXP UM0701-02 (firmware V1.6), PN532/C1 Rev. 3.6
#ifndef OSR_PN532_H
#define OSR_PN532_H

#include "OsrReader.h"

// 8-bit AVR: no PN532 (flash)
#if !defined(__AVR__)

// Host link of the PN532: whole frames (6.2)
class OsrFrameBus {
public:
  virtual bool begin() = 0; // true after a hard reset
  // false: not taken (I2C address NACK)
  virtual bool write(const uint8_t *frame, uint8_t len) = 0;
  virtual bool ready() = 0; // status byte, bit 0 RDY
  // Frame bytes after RDY, without status byte
  virtual void read(uint8_t *data, uint8_t len) = 0;
  virtual uint32_t ms() = 0;
  virtual void sleep(uint16_t ms) = 0; // 0: yield only
};

class OsrPn532 : public OsrReader {
public:
  explicit OsrPn532(OsrFrameBus *bus) : bus_(bus) {}
  void setBus(OsrFrameBus *bus) { bus_ = bus; }
  uint32_t now() override { return bus_->ms(); }
  uint16_t searchMs() const override { return 250; } // the chip repeats too
  bool seesNak() const override { return false; }

  bool begin() override;
  uint8_t version() override { return ver_; }
  uint8_t raw() const override { return OSR_RAW_BITS | OSR_RAW_NOCRC; }
  void field(bool on) override;
  bool fieldIsOn() override;
  bool wakeup(OsrTag &tag) override;
  void halt() override;
  OsrStatus transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc, uint8_t *rx,
                       uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs) override;
  bool mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) override;
  void mfcStop() override;
  // MIFARE commands through InDataExchange (UM0701-02 7.3.8)
  bool read16(uint8_t addr, uint8_t out[16]) override;
  bool mfcWrite(uint8_t block, const uint8_t data[16]) override;
  // Not ulWrite: InDataExchange hides the NAK

  // READ_SIG: status, 32 bytes, CRC
  // A 32-byte Wire cuts it: OSR_ERROR
  static const uint8_t FRAME_MAX = 44;

private:
  int cmd(const uint8_t *data, uint8_t len, uint8_t *resp, uint8_t respMax, uint16_t timeoutMs);
  bool waitReady(uint16_t ms);
  bool readRegs(const uint16_t *addr, uint8_t count, uint8_t *v);
  bool readReg(uint16_t addr, uint8_t *v) { return readRegs(&addr, 1, v); }
  bool writeRegs(const uint8_t *pairs, uint8_t count);
  void setTimeout(uint16_t ms);
  int list(uint8_t maxTags, bool restart, uint8_t *resp, uint8_t respMax);
  int exchange(const uint8_t *data, uint8_t len, uint8_t *resp, uint8_t respMax);

  OsrFrameBus *bus_;
  uint8_t ver_ = 0;
  uint8_t timeoutCode_ = 0; // RFConfiguration item 0x02, 0: unknown
  bool login_ = true;       // the chip may be in a session
};

#endif // __AVR__

#endif
