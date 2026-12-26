// The unchanged reader firmware: Pico or ESP32
#define ARDUINO 10819
#if !defined(ARDUINO_ARCH_ESP32)
#define ARDUINO_ARCH_RP2040
#endif

#include <Arduino.h>

// The Arduino build adds such prototypes
static bool uidArgOk(bool required);

#include <OmniSpool.ino>

std::string lineBuffers() { return std::string(g_lineBufs[0], sizeof(g_lineBufs)); }
