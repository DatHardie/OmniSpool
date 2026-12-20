#ifndef OSC_PROTOCOL_H
#define OSC_PROTOCOL_H

// Only for OmniSpoolCore .cpp files: names without Arduino.h
#if defined(ARDUINO) && defined(SP_PROTOCOL_VERSION) && !defined(SP_NO_PROGMEM)
#error "OmniSpoolProtocol.h came first, with PROGMEM"
#endif
#define SP_NO_PROGMEM
#include <OmniSpoolProtocol.h>

#endif // OSC_PROTOCOL_H
