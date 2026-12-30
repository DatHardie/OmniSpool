#ifndef OSD_WIDGETS_H
#define OSD_WIDGETS_H

#include "OsdFonts.h"

#include <OscText.h>

#include <lvgl.h>

#include <cstdint>
#include <string>

// Building blocks of the screens, 320 x 480
namespace osd::ui {

// UI concept, section 2
namespace color {
inline constexpr std::uint32_t Background = 0x101418, Surface = 0x1C232B, Raised = 0x2A3440, Line = 0x3A4756,
                               Text = 0xF2F5F7, Muted = 0xA9B4BF, Disabled = 0x66727E, Primary = 0x1565C0,
                               PrimaryLight = 0x64B5F6, Good = 0x2E7D32, GoodLight = 0x66BB6A, Warning = 0xF9A825,
                               Danger = 0xC62828, DangerLight = 0xEF5350, Pc = 0x5E35B1, PcLight = 0xB39DDB, White = 0xFFFFFF;
} // namespace color

using Size = fonts::Size;

lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, std::uint32_t background, int radius = 0);
lv_obj_t *circle(lv_obj_t *parent, int x, int y, int size, std::uint32_t background);
void outline(lv_obj_t *object, int width, std::uint32_t border);
// Wraps at w; the height follows the text
lv_obj_t *label(lv_obj_t *parent, int x, int y, int w, const std::string &text, Size size, std::uint32_t text_color);
// One line, too long texts end with dots
lv_obj_t *line(lv_obj_t *parent, int x, int y, int w, const std::string &text, Size size, std::uint32_t text_color);
int textWidth(const std::string &text, Size size);
// The smaller size for too long texts
lv_obj_t *fitted(lv_obj_t *parent, int x, int y, int w, const std::string &text, Size size, Size smaller,
                 std::uint32_t text_color);
lv_obj_t *centered(lv_obj_t *parent, int y, const std::string &text, Size size, std::uint32_t text_color);
lv_obj_t *symbol(lv_obj_t *parent, const char *symbol, bool large, std::uint32_t text_color);
// Crossed-out tag, 16 x 16
lv_obj_t *noTagSymbol(lv_obj_t *parent, int x, int y, std::uint32_t line_color);
// Spool from the side, 14 x 14
lv_obj_t *spoolSymbol(lv_obj_t *parent, int x, int y, std::uint32_t line_color);
// Whole area reacts to touch; clicked gets user
void onClick(lv_obj_t *object, lv_event_cb_t clicked, void *user);
// Centered text, at most two lines
lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, const std::string &text, std::uint32_t background);
// Scrolls when the content is higher
lv_obj_t *scrollArea(lv_obj_t *parent, int x, int y, int w, int h);

// RRGGBB or RRGGBBAA, else fallback
std::uint32_t parseColor(const std::string &hex, std::uint32_t fallback);

} // namespace osd::ui

#endif // OSD_WIDGETS_H
