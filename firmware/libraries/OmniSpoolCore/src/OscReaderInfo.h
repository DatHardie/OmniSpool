#ifndef OSC_READERINFO_H
#define OSC_READERINFO_H

#include "OscFeatures.h"
#include "OscText.h"

#include <string>
#include <vector>

// Identification and capabilities from "ready" or ping
namespace osc {

struct ReaderInfo
{
    // One reader slot
    struct Frontend
    {
        std::string chip; // empty: no reader chip found
        std::string version;
        std::vector<std::string> rf;
        std::vector<std::string> raw; // SP_RAW_*
        std::string bus;              // SP_BUS_*, empty if not sent
    };

    // Older firmware: only recognized and updated
    static constexpr int MinProtocol = 16;
    static constexpr int MinFirmware = 32;
    // Both limits if the reader names none
    static constexpr int DefaultLimit = 300;

    bool valid = false;
    int protocol = 0;
    int firmware = 0;
    std::string device;
    std::string mcu;
    std::string board; // image id; empty: choose by mcu
    std::vector<std::string> commands;
    std::vector<Frontend> readers;
    std::vector<std::string> chips; // accepted by the reader setting
    int maxLine = DefaultLimit;
    int maxData = DefaultLimit; // data bytes per reply
    std::vector<std::string> events;

    // Protocol as sent, 1 if missing or below
    static int protocolOf(int sent);
    // Positive limit as sent, else DefaultLimit
    static int limitOf(long long sent);

    bool isSupported() const { return valid && protocol >= MinProtocol; }
    bool supports(const std::string &command) const;
    bool hasEvent(const std::string &event) const;
    bool hasChip(int reader = 0) const;
    bool hasRf(const std::string &rf, int reader = 0) const;
#if OSC_FEATURE_PC_MESSAGES
    // Why it has no NFC-V, else empty
    Text noNfcV() const;
#endif
    bool hasRaw(const std::string &ability, int reader = 0) const;
    bool hasFullRaw(int reader = 0) const; // short frames, frames without CRC
};

} // namespace osc

#endif // OSC_READERINFO_H
