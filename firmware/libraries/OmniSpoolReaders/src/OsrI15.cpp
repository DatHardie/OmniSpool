#include "OsrI15.h"

#if !defined(__AVR__)

#include <string.h>

namespace {
// Request flags, DS13519 Tables 97-99
enum : uint8_t {
  HighRate = 0x02, InventoryFlag = 0x04, Address = 0x20, OneSlot = 0x20, Option = 0x40,
};
// Tags answer after 0.32 ms (Table 103)
const uint16_t InventoryMs = 5;
// Noise could look like endless collisions
const uint8_t MaxInventories = 160;

// Inventory with one slot; mask: first UID bits
OsrStatus ask(OsrReader &r, const uint8_t mask[8], uint8_t bits, OsrI15Tag &tag) {
  uint8_t f[3 + 8] = { HighRate | InventoryFlag | OneSlot, OSR_I15_INVENTORY, bits };
  const uint8_t bytes = (uint8_t)((bits + 7) / 8);
  memcpy(f + 3, mask, bytes);
  uint8_t rx[16], n = sizeof(rx);
  const OsrStatus st = r.i15Frame(f, (uint8_t)(3 + bytes), rx, &n, InventoryMs);
  if (st != OSR_OK) return st;
  // Flags, DSFID, UID (Table 106)
  if (n != 10 || (rx[0] & 0x01)) return OSR_ERROR;
  for (uint8_t i = 0; i < bits; i++)
    if (((rx[2 + i / 8] ^ mask[i / 8]) >> (i % 8)) & 1) return OSR_ERROR;
  tag.dsfid = rx[1];
  memcpy(tag.uid, rx + 2, 8);
  return OSR_OK;
}

// No answer to the inventory from now on
void stayQuiet(OsrReader &r, const uint8_t uid[8]) {
  uint8_t f[2 + 8] = { HighRate | Address, OSR_I15_STAY_QUIET };
  memcpy(f + 2, uid, 8);
  uint8_t rx[4], n = sizeof(rx);
  r.i15Frame(f, sizeof(f), rx, &n, InventoryMs);
}

bool isListed(const OsrI15Tag *tags, uint8_t n, const OsrI15Tag &tag) {
  for (uint8_t i = 0; i < n; i++)
    if (memcmp(tags[i].uid, tag.uid, 8) == 0) return true;
  return false;
}
} // namespace

bool osrI15ReadOnly(uint8_t code) {
  switch (code) {
    case 0x20: case 0x23: case 0x2B: case 0x2C: // blocks, system information, lock status
    case 0x30: case 0x33: case 0x3B: case 0x3C: // the same with 16-bit block numbers
      return true;
    default:
      return false;
  }
}

// Garbled answers: longer mask, both ways
uint8_t osrI15Inventory(OsrReader &r, OsrI15Tag *tags, uint8_t max) {
  uint8_t mask[8] = { 0 }, bits = 0, n = 0;
  for (uint8_t i = 0; i < MaxInventories && n < max; i++) {
    OsrI15Tag t;
    const OsrStatus st = ask(r, mask, bits, t);
    if (st == OSR_OK) {
      const bool isNew = !isListed(tags, n, t);
      if (isNew) tags[n++] = t;
      if (isNew && max > 1 && !r.i15Collisions()) {
        stayQuiet(r, t.uid); // a weaker one can answer now
        continue;
      }
    } else if (st != OSR_TIMEOUT && bits < 64) {
      bits++; // new bit is 0
      continue;
    }
    // Next branch: last 0 becomes 1
    while (bits && (mask[(bits - 1) / 8] >> ((bits - 1) % 8)) & 1) {
      bits--;
      mask[bits / 8] &= (uint8_t)~(1 << (bits % 8));
    }
    if (!bits) break;
    mask[(bits - 1) / 8] |= (uint8_t)(1 << ((bits - 1) % 8));
  }
  return n;
}

bool osrI15Present(OsrReader &r, const uint8_t uid[8]) {
  OsrI15Tag t;
  // Garbled answers are no absence
  for (uint8_t i = 0; i < OSR_TRIES; i++)
    if (ask(r, uid, 64, t) == OSR_OK) return true;
  return false;
}

OsrStatus osrI15Request(OsrReader &r, const uint8_t uid[8], const uint8_t *data, uint8_t len,
                        bool option, uint8_t *rx, uint8_t *rxLen) {
  const uint8_t head = len && data[0] >= OSR_I15_CUSTOM ? 2 : 1;
  if (len < head || len > OSR_I15_MAX_DATA) {
    *rxLen = 0;
    return OSR_ERROR;
  }
  uint8_t f[1 + 8 + OSR_I15_MAX_DATA];
  f[0] = (uint8_t)(HighRate | Address | (option ? Option : 0));
  memcpy(f + 1, data, head);
  memcpy(f + 1 + head, uid, 8);
  memcpy(f + 9 + head, data + head, len - head);
  return r.i15Frame(f, (uint8_t)(9 + len), rx, rxLen, OSR_FRAME_MS);
}

#endif // __AVR__
