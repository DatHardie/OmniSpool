#ifndef OSD_PANEL_H
#define OSD_PANEL_H

#include <cstdint>

// Screen and touch of the board, for LVGL
namespace osd::panel {

// After lv_init and Wire.begin; backlight stays off
bool begin();
// Else nothing wakes the display
bool hasTouch();
// Also restarts the timeout
void wake();
bool isOn();
// 1 to 5; a dark display stays dark
void setBrightness(int level);
// Off when untouched for offMs; 0: never
void turnOffAfter(std::uint32_t offMs);
#if defined(OSD_SCRIPT)
// Instead of a finger, short tap
void touch(int x, int fromY, int toY, int reads);
#endif

} // namespace osd::panel

#endif // OSD_PANEL_H
