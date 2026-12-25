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
// An app in the network: answers at once, costs power
void holdRadio(bool hold);
// New firmware from the PC; all 0: it has ended
void showUpdate(std::uint32_t done, std::uint32_t all);
// All of it is there: stops the UI task
void prepareRestart();

// The reader looks for a tag, or has found it
void waitsForTag(bool waits);

// Reply to pwdsave
struct PasswordReply
{
    std::string code; // SP_ERR_*, empty: ok
    std::string message;
    bool saved = false; // asked and saved
    int added = 0, renamed = 0;
};
// One line of pwdsave; the last one waits for the user
// More bytes from port withdraw the question
PasswordReply savePassword(int index, int count, const char *name, const std::uint8_t pwd[4],
                           const std::uint8_t pack[2], const char *uid, std::uint32_t waitMs, Stream &port);
// After an invalid line: forgets the ones before
void dropPasswords();

#if defined(OSD_SCRIPT)
// Test build, never shipped: controlled by script
// Request from port; true: handled here
bool script(const char *line, const Stream *port, Stream &pc);
// true: act as if no tag were there
bool isTagAway();
#endif

} // namespace osd

#endif // OMNISPOOL_DEVICE_H
