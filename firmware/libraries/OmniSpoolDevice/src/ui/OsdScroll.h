#ifndef OSD_SCROLL_H
#define OSD_SCROLL_H

#include <lvgl.h>

// The panel moves scrolled rows itself; only new rows are drawn
namespace osd::ui::scroll {

// Rows of the panel that show its memory shifted
struct Shift
{
    int top = 0, height = 0; // 0: none
    int offset = 0;          // memory row shown at top
};

struct Panel
{
    void (*shift)(const Shift &shift);
    // Fills the rows of a shift
    void (*blank)(const Shift &rows, lv_color_t color);
};
// Without it, scroll areas are drawn whole
void begin(lv_display_t *display, const Panel &panel);
// Call before other scroll handlers are added
void watch(lv_obj_t *area);

// Screen rows y1 to y2 lie at memory row
struct Part
{
    int y1, y2, row;
};
constexpr int MaxParts = 4;
int split(int y1, int y2, Part *parts);

} // namespace osd::ui::scroll

#endif // OSD_SCROLL_H
