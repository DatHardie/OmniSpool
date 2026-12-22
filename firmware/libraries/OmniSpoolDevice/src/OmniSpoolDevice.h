#ifndef OMNISPOOL_DEVICE_H
#define OMNISPOOL_DEVICE_H

#include <Stream.h>

// Screen, touch and UI task, display boards
namespace osd {

// After Wire.begin; false: no display
bool begin(int firmware);

// Port of the screens for the reader part
Stream &link();
// Before a tag command from port; false: busy
bool admit(const Stream *port);
// After every request from port
void done(const Stream *port);

#if defined(OSD_SCRIPT)
// Test build, never shipped: controlled by script
// Request from port; true: handled here
bool script(const char *line, const Stream *port, Stream &pc);
#endif

} // namespace osd

#endif // OMNISPOOL_DEVICE_H
