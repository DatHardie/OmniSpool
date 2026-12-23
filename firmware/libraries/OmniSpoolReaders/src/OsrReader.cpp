#include "OsrReader.h"

#include <string.h>

// ISO/IEC 14443-3 Annex B
void osrCrcA(const uint8_t *data, size_t len, uint8_t out[2]) {
  uint16_t crc = 0x6363;
  for (size_t i = 0; i < len; i++) {
    uint8_t b = data[i] ^ (uint8_t)crc;
    b ^= (uint8_t)(b << 4);
    crc = (crc >> 8) ^ ((uint16_t)b << 8) ^ ((uint16_t)b << 3) ^ (b >> 4);
  }
  out[0] = (uint8_t)crc;
  out[1] = (uint8_t)(crc >> 8);
}

#if !defined(__AVR__)
// DS13519 7.4.4: CRC over flags, command, data
void osrCrc15(const uint8_t *data, size_t len, uint8_t out[2]) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t b = 0; b < 8; b++) crc = (crc & 1) ? (crc >> 1) ^ 0x8408 : crc >> 1;
  }
  crc = (uint16_t)~crc;
  out[0] = (uint8_t)crc;
  out[1] = (uint8_t)(crc >> 8);
}
#endif

// RC522 compatibles cut it without an error (measured)
bool OsrReader::complete(OsrStatus st, uint8_t len, uint8_t bits, uint8_t want) {
  const bool all = len == want && !bits;
  several_ = st == OSR_COLLISION || (st == OSR_OK && len && !all) ? OSR_MAYBE_SEVERAL : OSR_ONE;
  return st == OSR_OK && all;
}

bool OsrReader::read16(uint8_t addr, uint8_t out[16]) {
  const uint8_t cmd[2] = { 0x30, addr };
  uint8_t rx[18], n = sizeof(rx), bits = 0;
  if (transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS) != OSR_OK || n != 16 || bits)
    return false;
  memcpy(out, rx, 16);
  return true;
}

int8_t OsrReader::ack(const uint8_t *tx, uint8_t len) {
  uint8_t rx[4], n = sizeof(rx), bits = 0;
  if (transceive(tx, len, 0, true, rx, &n, &bits, OSR_FRAME_MS) != OSR_OK || n != 1 || bits != 4)
    return -1;
  return (rx[0] & 0x0F) == 0x0A ? 1 : 0;
}

// WRITE: command, then 16 data bytes
bool OsrReader::mfcWrite(uint8_t block, const uint8_t data[16]) {
  const uint8_t cmd[2] = { 0xA0, block };
  return ack(cmd, 2) == 1 && ack(data, 16) == 1;
}

bool OsrReader::ulWrite(uint8_t page, const uint8_t data[4]) {
  const uint8_t cmd[6] = { 0xA2, page, data[0], data[1], data[2], data[3] };
  return ack(cmd, 6) == 1;
}
