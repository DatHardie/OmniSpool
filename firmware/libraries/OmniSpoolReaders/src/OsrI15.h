// ISO/IEC 15693 requests for every reader chip.
// Frames, flags, errors: ST DS13519 7.4
#ifndef OSR_I15_H
#define OSR_I15_H

#include "OsrReader.h"

// 8-bit AVR: no such reader chip
#if !defined(__AVR__)

// Request: flags, UID and CRC fit 64 bytes
static const uint8_t OSR_I15_MAX_DATA = 64 - 1 - 8 - 2;

// Request codes
enum : uint8_t {
  OSR_I15_INVENTORY = 0x01, OSR_I15_STAY_QUIET = 0x02,
  OSR_I15_CUSTOM = 0xA0, // from here on: manufacturer code follows
};

// Codes that only read (DS13519 Table 104)
bool osrI15ReadOnly(uint8_t code);
// Tags in the field, up to max. More than one asked
// and no i15Collisions(): they are quiet afterwards
uint8_t osrI15Inventory(OsrReader &r, OsrI15Tag *tags, uint8_t max);
// Does exactly this tag answer?
bool osrI15Present(OsrReader &r, const uint8_t uid[8]);
// Addressed request; rx: response flags and data.
// data: code, manufacturer code from A0h on, parameters
OsrStatus osrI15Request(OsrReader &r, const uint8_t uid[8], const uint8_t *data, uint8_t len,
                        bool option, uint8_t *rx, uint8_t *rxLen);

#endif // __AVR__

#endif
