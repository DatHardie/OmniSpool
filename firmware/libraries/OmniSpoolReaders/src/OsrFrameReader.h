// Select, halt and CRC for frame-only chips
#ifndef OSR_FRAMEREADER_H
#define OSR_FRAMEREADER_H

#include "OsrReader.h"

#include <string.h>

// Chip has xfer(), one frame without CRC, and
// collision(), from bit 0 of rx[0], -1 unknown.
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
  const OsrStatus st = chip().xfer(tx, txLen, txBits, 0, rx, rxLen, rxBits, timeoutMs);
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
  memset(buf, 0, 9);
  buf[0] = (uint8_t)(0x93 + 2 * level);
  uint8_t known = 0; // UID bits known at this level
  for (uint8_t guard = 0; guard < 40; guard++) {
    uint8_t txBits, used, respLen, rxBits = 0, *resp;
    if (known >= 32) {
      buf[1] = 0x70; // SELECT
      buf[6] = buf[2] ^ buf[3] ^ buf[4] ^ buf[5];
      osrCrcA(buf, 7, buf + 7);
      txBits = 0;
      used = 9;
      resp = buf + 6;
      respLen = 3;
    } else {
      txBits = known % 8;
      const uint8_t idx = 2 + known / 8;
      buf[1] = (uint8_t)((idx << 4) | txBits); // NVB
      used = idx + (txBits ? 1 : 0);
      resp = buf + idx;
      respLen = 9 - idx;
    }
    const OsrStatus st = chip().xfer(buf, used, txBits, txBits, resp, &respLen, &rxBits, OSR_FRAME_MS);
    if (st == OSR_COLLISION) {
      const int8_t coll = chip().collision();
      if (coll < 0) return false;
      const uint8_t pos = (uint8_t)(8 * (known / 8) + coll + 1);
      if (pos <= known || pos > 32) return false;
      known = pos; // take the tag with a 1 there
      buf[1 + known / 8 + (known % 8 ? 1 : 0)] |= (uint8_t)(1 << ((known - 1) % 8));
      continue;
    }
    if (st != OSR_OK) return false;
    if (known < 32) {
      known = 32;
      continue;
    }
    if (respLen != 3 || rxBits) return false;
    uint8_t c[2];
    osrCrcA(buf + 6, 1, c);
    return c[0] == buf[7] && c[1] == buf[8];
  }
  return false;
}

// WUPA wakes halted tags too
template<class Chip>
bool OsrFrameReader<Chip>::activate(OsrTag &tag) {
  const uint8_t wupa = 0x52;
  uint8_t n = 2, bits = 0;
  const OsrStatus st = chip().xfer(&wupa, 1, 7, 0, tag.atqa, &n, &bits, OSR_FRAME_MS);
  if (st != OSR_COLLISION && (st != OSR_OK || n != 2 || bits)) return false;
  uint8_t buf[9];
  for (uint8_t level = 0; level < 3; level++) {
    if (!selectLevel(level, buf)) return false;
    const bool ct = buf[2] == 0x88; // cascade tag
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
  const OsrStatus st = chip().xfer(buf, txLen, 0, 0, rx, rxLen, &bits, timeoutMs, airMs);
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
