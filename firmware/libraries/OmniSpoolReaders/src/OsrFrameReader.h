// Select, halt and CRC for frame-only chips
#ifndef OSR_FRAMEREADER_H
#define OSR_FRAMEREADER_H

#include "OsrReader.h"

#include <string.h>

// Chip has xfer(), one frame without CRC.
// A template: virtual hooks cost AVR flash
template<class Chip>
class OsrFrameReader : public OsrReader {
public:
  bool wakeup(OsrTag &tag) override {
    mfcStop();
    return activate(tag);
  }
  void halt() override;
  OsrStatus transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc, uint8_t *rx,
                       uint8_t *rxLen, uint8_t *rxBits, uint16_t timeoutMs) override;

protected:
  bool activate(OsrTag &tag);
#if !defined(__AVR__)
  // i15Frame() of the chip
  OsrStatus i15Transceive(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                          uint16_t timeoutMs);
#endif

private:
  Chip &chip() { return *static_cast<Chip *>(this); }
  bool selectLevel(uint8_t level, uint8_t buf[9]);
};

// CRC_A by the host, chip CRC stays off
template<class Chip>
OsrStatus OsrFrameReader<Chip>::transceive(const uint8_t *tx, uint8_t txLen, uint8_t txBits, bool crc,
                                           uint8_t *rx, uint8_t *rxLen, uint8_t *rxBits,
                                           uint16_t timeoutMs) {
  uint8_t buf[64];
#if defined(__AVR__)
  // The sketch checks the rest (flash)
  if (crc && (txBits || txLen > sizeof(buf) - 2)) {
#else
  if (!txLen || txBits > 7 || txLen > sizeof(buf) || (crc && (txBits || txLen > sizeof(buf) - 2))) {
#endif
    *rxLen = 0;
    *rxBits = 0;
    return OSR_ERROR;
  }
  if (crc) {
    memcpy(buf, tx, txLen);
    osrCrcA(buf, txLen, buf + txLen);
    tx = buf;
    txLen += 2;
  }
  const OsrStatus st = chip().xfer(tx, txLen, txBits, rx, rxLen, rxBits, timeoutMs);
  if (st != OSR_OK || !crc) return st;
  if (*rxLen == 1 && *rxBits == 4) return OSR_OK; // ACK or NAK
  if (*rxLen < 3 || *rxBits) return OSR_ERROR;
  uint8_t c[2];
  osrCrcA(rx, *rxLen - 2, c);
  if (c[0] != rx[*rxLen - 2] || c[1] != rx[*rxLen - 1]) return OSR_ERROR;
  *rxLen -= 2;
  return OSR_OK;
}

// One cascade level; buf[2..5] UID part, buf[6] SAK
template<class Chip>
bool OsrFrameReader<Chip>::selectLevel(uint8_t level, uint8_t buf[9]) {
  buf[0] = (uint8_t)(0x93 + 2 * level);
  buf[1] = 0x20; // no UID bits known
  uint8_t n = 5, bits = 0;
  OsrStatus st = chip().xfer(buf, 2, 0, buf + 2, &n, &bits, OSR_FRAME_MS);
  if (!complete(st, n, bits, 5)) return false;
  buf[1] = 0x70; // SELECT
  buf[6] = buf[2] ^ buf[3] ^ buf[4] ^ buf[5];
  osrCrcA(buf, 7, buf + 7);
  n = 3;
  st = chip().xfer(buf, 9, 0, buf + 6, &n, &bits, OSR_FRAME_MS);
  if (!complete(st, n, bits, 3)) return false;
  uint8_t c[2];
  osrCrcA(buf + 6, 1, c);
  return c[0] == buf[7] && c[1] == buf[8];
}

// WUPA wakes halted tags too
template<class Chip>
bool OsrFrameReader<Chip>::activate(OsrTag &tag) {
  const uint8_t wupa = 0x52;
  uint8_t n = 2, bits = 0;
  const OsrStatus st = chip().xfer(&wupa, 1, 7, tag.atqa, &n, &bits, OSR_FRAME_MS);
  if (!complete(st, n, bits, 2)) return false;
  uint8_t buf[9];
  for (uint8_t level = 0; level < 3; level++) {
    if (!selectLevel(level, buf)) return false;
    const bool ct = buf[6] & 0x04; // cascade tag before the UID
    memcpy(tag.uid + 3 * level, buf + (ct ? 3 : 2), ct ? 3 : 4);
    if (!(buf[6] & 0x04)) { // UID complete
      tag.sak = buf[6];
      tag.uidLen = (uint8_t)(3 * level + 4);
      return true;
    }
  }
  return false;
}

template<class Chip>
void OsrFrameReader<Chip>::halt() {
  const uint8_t cmd[2] = { 0x50, 0x00 };
  uint8_t rx[4], n = sizeof(rx), bits = 0;
  transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS);
}

#if !defined(__AVR__)
// CRC by the host, as for ISO 14443-A
template<class Chip>
OsrStatus OsrFrameReader<Chip>::i15Transceive(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen,
                                              uint16_t timeoutMs) {
  uint8_t buf[64], bits = 0;
  if (!txLen || txLen > sizeof(buf) - 2) {
    *rxLen = 0;
    return OSR_ERROR;
  }
  memcpy(buf, tx, txLen);
  osrCrc15(buf, txLen, buf + txLen);
  txLen += 2;
  // 302 us per byte at 26 kbit/s
  const uint16_t airMs = 11 + ((uint16_t)txLen + *rxLen) / 3;
  const OsrStatus st = chip().xfer(buf, txLen, 0, rx, rxLen, &bits, timeoutMs, airMs);
  if (st != OSR_OK) return st;
  if (*rxLen < 3 || bits) return OSR_ERROR;
  uint8_t c[2];
  osrCrc15(rx, *rxLen - 2, c);
  if (c[0] != rx[*rxLen - 2] || c[1] != rx[*rxLen - 1]) return OSR_ERROR;
  *rxLen -= 2;
  return OSR_OK;
}
#endif

#endif
