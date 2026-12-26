// Adapted from M5Unit-NFC 0.2.0 and M5Utility 0.3.1
// Copyright (c) 2024-2025 M5Stack Technology CO LTD, MIT
#include "OsrCrypto1.h"

#if !defined(__AVR__)

namespace {
// Feedback taps: M5Unit-NFC mifare_classic_crypto1.hpp:22
const uint64_t Taps = 0x846B50D41170ULL;
const uint64_t Mask = 0xFFFFFFFFFFFFULL;

inline uint8_t at(uint64_t s, uint8_t i) { return (uint8_t)((s >> i) & 1); }
inline uint8_t fa(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
  return (uint8_t)(((a | b) ^ (a & d)) ^ (c & ((a ^ b) | d)));
}
inline uint8_t fb(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
  return (uint8_t)(((a & b) | c) ^ ((a ^ b) & (c | d)));
}
inline uint8_t fc(uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint8_t e) {
  return (uint8_t)((a | ((b | e) & (d ^ e))) ^ ((a ^ (b & d)) & ((c ^ d) | (b & e))));
}
}

uint8_t osrOddParity(uint8_t v) {
  v ^= (uint8_t)(v >> 4);
  v ^= (uint8_t)(v >> 2);
  v ^= (uint8_t)(v >> 1);
  return (uint8_t)(~v & 1);
}

void OsrCrypto1::init(const uint8_t key[6]) {
  s_ = 0;
  // First key bit ends at bit 47
  for (uint8_t i = 0; i < 48; i++)
    s_ |= (uint64_t)((key[i >> 3] >> (i & 7)) & 1) << (47 - i);
}

uint8_t OsrCrypto1::peek() const {
  const uint8_t b5 = fb(at(s_, 6), at(s_, 4), at(s_, 2), at(s_, 0));
  const uint8_t a4 = fa(at(s_, 14), at(s_, 12), at(s_, 10), at(s_, 8));
  const uint8_t b3 = fb(at(s_, 22), at(s_, 20), at(s_, 18), at(s_, 16));
  const uint8_t b2 = fb(at(s_, 30), at(s_, 28), at(s_, 26), at(s_, 24));
  const uint8_t a1 = fa(at(s_, 38), at(s_, 36), at(s_, 34), at(s_, 32));
  return fc(a1, b2, b3, a4, b5);
}

uint8_t OsrCrypto1::step(uint8_t in, bool enc) {
  const uint8_t z = peek();
  uint64_t t = s_ & Taps;
  t ^= t >> 32;
  t ^= t >> 16;
  t ^= t >> 8;
  t ^= t >> 4;
  t ^= t >> 2;
  t ^= t >> 1;
  s_ = ((s_ << 1) & Mask) | (uint64_t)((t ^ in ^ (enc ? z : 0)) & 1);
  return z;
}

uint8_t OsrCrypto1::step8(uint8_t in, bool enc) {
  uint8_t v = 0;
  for (uint8_t i = 0; i < 8; i++) v |= (uint8_t)(step((uint8_t)((in >> i) & 1), enc) << i);
  return v;
}

// 16-bit LFSR x16+x14+x13+x11+1
void osrCrypto1Suc(const uint8_t in[4], uint8_t steps, uint8_t out[4]) {
  uint32_t x = (uint32_t)in[0] | (uint32_t)in[1] << 8 | (uint32_t)in[2] << 16 | (uint32_t)in[3] << 24;
  while (steps--) x = x >> 1 | ((x >> 16 ^ x >> 18 ^ x >> 19 ^ x >> 21) & 1) << 31;
  for (uint8_t i = 0; i < 4; i++) out[i] = (uint8_t)(x >> (8 * i));
}

#endif
