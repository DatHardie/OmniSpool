#ifndef OSC_ONLINE_H
#define OSC_ONLINE_H

#include "OscText.h"

#include <cstdint>
#include <string>

// Wi-Fi, servers and updates: rules and texts of all boards
namespace osc {

constexpr std::size_t MaxSsid = 32, MinWifiPassword = 8, MaxWifiPassword = 63; // bytes

enum class Online : std::uint8_t {
    // Wi-Fi
    NotConnected,
    WrongPassword,
    NoSuchNetwork,
    OtherProtection,
    NoAddress,
    Full,
    Refused,
    NotStarted,
    NotSaved,
    BadName,
    BadPassword,
    // Reasons for no answer, parts of a sentence
    HostNotFound,
    NotReachable,
    NotEncrypted, // code
    TimedOut,     // seconds
    NoAnswer,
    NoMemory,
    Lost,
    SentOn,
    // Update
    BadAddress,
    NoServer,       // reason
    DownloadFailed, // reason
    StatusCode,     // of the server
    NoFile,
    NoSize,
    OtherVersion,
    OtherBoard,
    TooLarge,
    NoRoom,
    NeedsReset, // ESP8266 after a flash over USB
    WriteFailed,
    Damaged,
    NotUsable,
    Count
};
Text onlineText(Online what); // some have a %1
// A reader's English text again, to translate it
Text onlineText(const std::string &english);

// Of a lost connection: wifi_err_reason_t, same on ESP8266
Online wifiIssue(int reason);

// Empty password: open network. Empty: may be tried
Text wifiEntryError(const std::string &ssid, const std::string &password);

} // namespace osc

#endif // OSC_ONLINE_H
