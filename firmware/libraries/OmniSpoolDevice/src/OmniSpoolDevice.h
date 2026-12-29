#ifndef OMNISPOOL_DEVICE_H
#define OMNISPOOL_DEVICE_H

#include <Stream.h>

#include <cstdint>
#include <string>

// Screen, touch and UI task, display boards
namespace osd {

// After Wire.begin; false: no display
bool begin(int firmware, const char *board);

// Port of the screens for the reader part
Stream &link();
// Before a tag command from port; false: busy
bool admit(const Stream *port);
// After every request from port
void done(const Stream *port);
// The screens search in parts, others at once
std::uint32_t searchMs(const Stream *port, std::uint32_t waitMs);

// The network the screens have joined; from loop()
struct Joined
{
    std::string ssid, address; // empty address: not joined now
};
Joined joined();
bool isJoined();
// Network app: answers at once, costs power
void holdRadio(bool hold);
// New firmware from the PC; all 0: ended
void showUpdate(std::uint32_t done, std::uint32_t all);
// Complete: stops the UI task
void prepareRestart();

// The reader seeks a tag or has one
void waitsForTag(bool waits);

// Reply to pwdsave and spoolsave
struct SaveReply
{
    std::string code; // SP_ERR_*, empty: ok
    std::string message;
    bool saved = false; // asked and saved
    int added = 0, renamed = 0;
};
// A pwdsave line; the last awaits the user
// More bytes from port withdraw the question
SaveReply savePassword(int index, int count, const char *name, const std::uint8_t pwd[4],
                       const std::uint8_t pack[2], const char *uid, std::uint32_t waitMs, Stream &port);
// After an invalid line: forgets the ones before
void dropPasswords();
// Spoolman server; awaits the user as above
SaveReply saveServer(const char *address, const char *user, const char *password, std::uint32_t waitMs, Stream &port);

// Data of the tag types on the card
struct DataDate
{
    const char *key; // of the reply
    std::string date; // empty: none
    bool isUsed = true; // its tag type is on the start screen
};
inline constexpr int DataKinds = 4;
// false: noCard says why
bool dataDates(DataDate dates[DataKinds], std::string *noCard);
// A file from the PC in packed blocks
struct DataAnswer
{
    std::string code; // SP_ERR_*, empty: ok
    std::string message;
};
DataAnswer beginData(const char *name, std::uint32_t size, std::uint32_t packed, const char *sha256);
// Only at dataOffset(); the last one saves
// Nothing runs after an error or the end
DataAnswer addData(std::uint32_t offset, const std::uint8_t *data, std::size_t size);
std::uint32_t dataOffset();
bool isTakingData();
void dropData();

#if defined(OSD_SCRIPT)
// Test build, never shipped: controlled by script
// Request from port; true: handled here
bool script(const char *line, const Stream *port, Stream &pc);
// true: act as if no tag were there
bool isTagAway();
#endif

} // namespace osd

#endif // OMNISPOOL_DEVICE_H
