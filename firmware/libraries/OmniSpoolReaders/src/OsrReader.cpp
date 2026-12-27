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

OsrStatus OsrReader::stripCrcA(uint8_t *rx, uint8_t *rxLen, uint8_t rxBits) {
  const uint8_t len = *rxLen;
  if (len == 1 && rxBits == 4) return OSR_OK;
  if (len < 3 || rxBits) return OSR_ERROR;
  uint8_t c[2];
  osrCrcA(rx, len - 2, c);
  if (c[0] != rx[len - 2] || c[1] != rx[len - 1]) return OSR_ERROR;
  *rxLen = (uint8_t)(len - 2);
  return OSR_OK;
}

bool OsrReader::read16(uint8_t addr, uint8_t out[16]) {
  const uint8_t cmd[2] = { 0x30, addr };
  uint8_t rx[18], n = sizeof(rx), bits = 0;
#if defined(__AVR__)
  if (transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS) != OSR_OK || n != 16 || bits)
    return false;
#else
  const OsrStatus st = transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS);
  refused_ = st == OSR_OK && isRefusal(rx, n, bits);
  if (st != OSR_OK || n != 16 || bits) return false;
#endif
  memcpy(out, rx, 16);
  return true;
}

int8_t OsrReader::ack(const uint8_t *tx, uint8_t len) {
  uint8_t rx[4], n = sizeof(rx), bits = 0;
#if defined(__AVR__)
  if (transceive(tx, len, 0, true, rx, &n, &bits, OSR_FRAME_MS) != OSR_OK || n != 1 || bits != 4)
    return -1;
#else
  const OsrStatus st = transceive(tx, len, 0, true, rx, &n, &bits, OSR_FRAME_MS);
  refused_ = st == OSR_OK && isRefusal(rx, n, bits);
  if (st != OSR_OK || n != 1 || bits != 4) return -1;
#endif
  return (rx[0] & 0x0F) == 0x0A ? 1 : 0;
}

// WRITE: command, then 16 data bytes
bool OsrReader::mfcWrite(uint8_t block, const uint8_t data[16]) {
  const uint8_t cmd[2] = { 0xA0, block };
#if defined(__AVR__)
  return ack(cmd, 2) == 1 && ack(data, 16) == 1;
#else
  sent_ = false;
  if (ack(cmd, 2) != 1) return false;
  sent_ = true;
  return ack(data, 16) == 1;
#endif
}

#if !defined(__AVR__)
namespace {
bool isTrailer(uint8_t block) { return block < 128 ? block % 4 == 3 : block % 16 == 15; }

// No key changes it (MF1S50YYX_V1 Table 7)
bool isFinal(const uint8_t trailer[16]) {
  const bool c1 = trailer[7] & 0x80, c2 = trailer[8] & 0x08, c3 = trailer[8] & 0x80;
  return c2 && (c1 || !c3);
}
} // namespace

// Garbled frames are repeated, another tag ends it
bool OsrReader::find(const OsrTag &tag, Wait wait) {
  halt();
  const uint32_t start = now();
  for (uint16_t tries = 0; tries < 2 || (tries < 4000 && now() - start < searchMs()); tries++) {
    OsrTag found;
    if (wakeup(found)) {
      if (found.uidLen == tag.uidLen && memcmp(found.uid, tag.uid, tag.uidLen) == 0) return true;
      break;
    }
    if (several_) halt();
    wait(1); // PN71xx: until its next poll
  }
  // Another tag may have missed the HLTA
  field(false);
  wait(10);
  field(true);
  wait(10);
  return false;
}

// Many clones need the halt before another login
int8_t OsrReader::mfcOpen(uint8_t block, const uint8_t key[6], bool keyB, const OsrTag &tag, Wait wait,
                          uint8_t tries) {
  for (tries *= patience; tries--;) {
    if (!find(tag, wait)) return -1;
    if (mfcAuth(block, key, keyB, tag)) return 1;
  }
  return 0;
}

int8_t OsrReader::mfcStored(uint8_t block, const uint8_t data[16], const uint8_t key[6], bool keyB,
                            const OsrTag &tag, Wait wait, uint8_t tries) {
  const bool trailer = isTrailer(block);
  OsrTag t = tag;
  if (block == 0) memcpy(t.uid, data, 4); // the tag has the new UID
  uint8_t now[16];
  const uint8_t *with = trailer ? data : key;
  const bool b = !trailer && keyB;
  // A garbled answer is no refusal
  for (uint8_t reads = tries * patience, refusals = 0;;) {
    const int8_t open = mfcOpen(block, with, b, t, wait, tries);
    if (open != 1) return open;
    if (read16(block, now)) break;
    refusals += refused_ && seesNak();
    if (!--reads || refusals == OSR_REFUSALS) return 0;
  }
  if (!trailer) return memcmp(now, data, 16) == 0;
  if (memcmp(now + 6, data + 6, 4) != 0) return 0;
  static const uint8_t hidden[6] = {}; // how a key B reads
  if (memcmp(now + 10, hidden, 6) != 0) return memcmp(now + 10, data + 10, 6) == 0;
  return mfcOpen(block, data + 10, true, t, wait);
}

// A saving tag disturbs its own answer
bool OsrReader::mfcWriteAgain(uint8_t block, const uint8_t data[16], const uint8_t key[6], bool keyB,
                              const OsrTag &tag, Wait wait) {
  // Block 0, final trailers: data twice at most
  uint8_t sends = block == 0 || (isTrailer(block) && isFinal(data)) ? 2 : 0xFF;
  uint8_t tries = (OSR_TRIES - 1) * patience;
  bool sent = false; // the data went out
  const uint32_t start = this->now();
  for (uint8_t refusals = 0;; tries--) {
    const bool refused = refused_;
    refusals += refused;
    if (sent_) {
      sent = true;
      sends--;
    }
    // The time cuts only the extra tries
    const bool late = tries <= (OSR_TRIES - 1) * (patience - 1) && this->now() - start >= 5000;
    const bool last = !tries || !sends || refusals == OSR_REFUSALS || late;
    wait(OSR_FRAME_MS); // until the tag is done
    // Refused: perhaps stored before, few tries
    const int8_t stored = !sent && !refused ? 0 : mfcStored(block, data, key, keyB, tag, wait, !refused ? OSR_TRIES : last ? 3 : 1);
    // Block 0 not stored: still the old UID
    if (stored > 0 || (stored < 0 && block != 0)) return stored > 0;
    if (last) return false;
    const int8_t open = mfcOpen(block, key, keyB, tag, wait);
    // Old key or UID fails: stored after all?
    if (open < 0 && block != 0) return false;
    if (open != 1) return refused && mfcStored(block, data, key, keyB, tag, wait) > 0;
    if (mfcWrite(block, data)) return true;
  }
}

bool OsrReader::ulWriteSure(uint8_t page, const uint8_t data[4], bool (*again)(uint16_t ms), uint8_t tries) {
  while (!ulWrite(page, data))
    if (!--tries || !again(OSR_FRAME_MS)) return false; // until the tag is done
  return true;
}
#endif

bool OsrReader::ulWrite(uint8_t page, const uint8_t data[4]) {
  const uint8_t cmd[6] = { 0xA2, page, data[0], data[1], data[2], data[3] };
  return ack(cmd, 6) == 1;
}
