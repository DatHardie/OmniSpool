// Reader front ends of the OmniSpool firmware.
// No Arduino headers: drivers build on the PC.
#ifndef OSR_READER_H
#define OSR_READER_H

#include <stddef.h>
#include <stdint.h>

// ISO 14443-A tag after anticollision
struct OsrTag {
  uint8_t uid[10];
  uint8_t uidLen;
  uint8_t atqa[2]; // as received, LSB first
  uint8_t sak;
};

// ISO/IEC 15693 tag after the inventory
struct OsrI15Tag {
  uint8_t uid[8]; // as received, LSB first
  uint8_t dsfid;
};

enum OsrStatus : uint8_t { OSR_OK, OSR_TIMEOUT, OSR_ERROR, OSR_COLLISION };
// Garbled answer: maybe; two UIDs: sure
enum OsrSeveral : uint8_t { OSR_ONE, OSR_MAYBE_SEVERAL, OSR_SEVERAL };

// Frames the raw command can send
enum : uint8_t {
  OSR_RAW_BITS = 1,  // last byte with 1-7 bits
  OSR_RAW_NOCRC = 2, // frames without CRC_A
};

// Wait time of ordinary tag commands
static const uint16_t OSR_FRAME_MS = 25;
// WUPA to SELECT: 2.5 ms, login 1 ms
// (MF1S50YYX_V1 Figure 4, Table 21)
// HLTA: no answer
#if defined(__AVR__)
static const uint16_t OSR_SELECT_MS = OSR_FRAME_MS;
#else
static const uint16_t OSR_SELECT_MS = 5;
// Bad contact: one frame in six gets garbled
// 0.17^6: one failure in 40000
static const uint8_t OSR_TRIES = 6;
// Fewer: a wrong key takes all of them
static const uint8_t OSR_LOGINS = 5;
// So many intact NAKs are a refusal
static const uint8_t OSR_REFUSALS = 3;
#endif

// ISO/IEC 14443-3 CRC_A, LSB first
void osrCrcA(const uint8_t *data, size_t len, uint8_t out[2]);
#if !defined(__AVR__)
// ISO/IEC 15693 CRC (ISO/IEC 13239), LSB first
void osrCrc15(const uint8_t *data, size_t len, uint8_t out[2]);
#endif

// Register access and time of one bus
class OsrRegBus {
public:
  virtual bool begin() = 0; // true after a hard reset
  virtual void write(uint8_t reg, const uint8_t *data, uint8_t len) = 0;
  virtual void read(uint8_t reg, uint8_t *data, uint8_t len) = 0;
  virtual uint32_t ms() = 0;
  virtual void sleep(uint16_t ms) = 0; // 0: yield only
};

// AVR has no PN532: direct calls save flash
#if defined(__AVR__)
#define OSR_MIFARE_VIRTUAL
#else
#define OSR_MIFARE_VIRTUAL virtual
#endif

class OsrReader {
public:
  virtual bool begin() = 0; // true if the chip answers
  virtual uint8_t version() = 0;
  virtual uint8_t raw() const = 0; // OSR_RAW_* flags
  virtual void field(bool on) = 0;
  virtual bool fieldIsOn() = 0;
  // WUPA, anticollision, select; one tag only
  virtual bool wakeup(OsrTag &tag) = 0;
  // Why the last wakeup() failed: several tags
  OsrSeveral several() const { return several_; }
#if !defined(__AVR__)
  // Bits of a cut ATQA; 0: whole
  uint8_t atqaCut() const { return atqaCut_; }
#endif
  virtual void halt() = 0;
  // crc: add CRC_A, strip it from the reply
  virtual OsrStatus transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc,
                               uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits,
                               uint16_t timeoutMs) = 0;
  virtual bool mfcAuth(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag) = 0;
  virtual void mfcStop() = 0;

  // READ 0x30: 16 bytes (NTAG pages, MIFARE block)
  OSR_MIFARE_VIRTUAL bool read16(uint8_t addr, uint8_t out[16]);
  // 1 ACK, 0 NAK, -1 no valid answer
  int8_t ack(const uint8_t *tx, uint8_t len);
  // PN532: through its own MIFARE command
  OSR_MIFARE_VIRTUAL bool mfcWrite(uint8_t block, const uint8_t data[16]);
  OSR_MIFARE_VIRTUAL bool ulWrite(uint8_t page, const uint8_t data[4]);

#if !defined(__AVR__)
  // Again if the answer gets lost, same data
  // again: waits, selects the tag; false: gone
  bool ulWriteSure(uint8_t page, const uint8_t data[4], bool (*again)(uint16_t ms), uint8_t tries = 2);
  typedef void (*Wait)(uint16_t ms);
  // After a failed mfcWrite(): the answer may lack
  bool mfcWriteAgain(uint8_t block, const uint8_t data[16], const uint8_t key[6], bool keyB,
                     const OsrTag &tag, Wait wait);
  // Clock of the bus; 0: only tries count
  virtual uint32_t now() { return 0; }
  // Table 10: NAK 0h, 4h invalid operation
  // 1h, 5h: the command arrived garbled
  static bool isRefusal(const uint8_t *rx, uint8_t len, uint8_t bits) {
    return len == 1 && bits == 4 && (rx[0] & 0x0B) == 0;
  }
  // Factor for the tries at very bad contact
  uint8_t patience = 1;
  // The last read16(), ack(), mfcWrite() got one
  bool isRefused() const { return refused_; }
  // false: read16() cannot tell refused from garbled
  virtual bool seesNak() const { return true; }
  // How long to look for a lost tag
  virtual uint16_t searchMs() const { return 1000; }
  // ISO/IEC 15693: 26 kbit/s, one subcarrier
  virtual bool i15() const { return false; }
  // Field on for ISO 15693; field(true) goes back
  virtual bool i15Field() { return false; }
  // false: a stronger tag hides the others
  virtual bool i15Collisions() const { return true; }
  // Adds the CRC, strips it from the reply
  virtual OsrStatus i15Frame(const uint8_t *, uint8_t, uint8_t *, uint8_t *rxLen, uint16_t) {
    *rxLen = 0;
    return OSR_ERROR;
  }
#endif

protected:
  // Answer of one tag, all bits; sets several_
  bool complete(OsrStatus st, uint8_t len, uint8_t bits, uint8_t want);
  // Checks and removes CRC_A; ACK, NAK have none
  static OsrStatus stripCrcA(uint8_t *rx, uint8_t *rxLen, uint8_t rxBits);
#if !defined(__AVR__)
  bool find(const OsrTag &tag, Wait wait);
  // 1 yes, 0 no, -1 tag gone
  int8_t mfcOpen(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag, Wait wait,
                 uint8_t tries = OSR_TRIES);
  int8_t mfcStored(uint8_t block, const uint8_t data[16], const uint8_t key[6], bool keyB,
                   const OsrTag &tag, Wait wait, uint8_t tries = OSR_TRIES);

  bool refused_ = false;
  uint8_t atqaCut_ = 0;
  bool sent_ = true; // mfcWrite() got to the data
#endif

  OsrSeveral several_ = OSR_ONE;
};

#endif
