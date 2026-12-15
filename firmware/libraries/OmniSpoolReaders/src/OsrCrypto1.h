// MIFARE Classic Crypto1 for chips without it
// Adapted from M5Unit-NFC 0.2.0 and M5Utility 0.3.1
// Copyright (c) 2024-2025 M5Stack Technology CO LTD, MIT
// License text: THIRD_PARTY_NOTICES.md
#ifndef OSR_CRYPTO1_H
#define OSR_CRYPTO1_H

#include <stdint.h>

#if !defined(__AVR__)

class OsrCrypto1 {
public:
  void init(const uint8_t key[6]);
  // Keystream bit; enc: in is ciphertext
  uint8_t step(uint8_t in, bool enc);
  // Eight bits, LSB first
  uint8_t step8(uint8_t in, bool enc);
  // Next keystream bit, state unchanged
  uint8_t peek() const;

private:
  uint64_t s_ = 0; // bit 47 leaves first
};

// Tag PRNG, bytes as sent
void osrCrypto1Suc(const uint8_t in[4], uint8_t steps, uint8_t out[4]);
// 1 for an even number of ones
uint8_t osrOddParity(uint8_t v);

#endif
#endif
