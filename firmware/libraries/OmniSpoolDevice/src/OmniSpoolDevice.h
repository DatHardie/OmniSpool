#ifndef OMNISPOOL_DEVICE_H
#define OMNISPOOL_DEVICE_H

// Screen, touch and UI task, display boards
namespace osd {

// After Wire.begin; false: no display
bool begin(int firmware);

} // namespace osd

#endif // OMNISPOOL_DEVICE_H
