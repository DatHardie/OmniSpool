#ifndef OMNISPOOL_UPDATE_H
#define OMNISPOOL_UPDATE_H

#include <stddef.h>
#include <stdint.h>

// New firmware beside the running one, then a restart
// ESP32: second slot, back to the old one after a crash
// ESP8266: its boot loader copies it, no way back
namespace osu {

enum class Begun { Yes, NoRoom, NeedsReset };
enum class Written { Yes, WrongChip, Failed };

Begun begin(uint32_t size, const char *md5);
Begun begin(uint32_t size, const uint8_t sha256[32]);
bool isIntact(const uint8_t *data, size_t len, const char *md5); // of a block
Written write(uint8_t *data, size_t len);
// All bytes there and intact: next start runs it
bool finish();
void cancel();

// This start works: keep the version
void confirm(); // again: no effect

} // namespace osu

#endif // OMNISPOOL_UPDATE_H
