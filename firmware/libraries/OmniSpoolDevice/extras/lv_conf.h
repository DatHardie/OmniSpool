/* LVGL 9.6.1 settings; rest are defaults */
#ifndef LV_CONF_H
#define LV_CONF_H

/* C library instead of LVGL's own heap */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

/* ST7796S panel through the generic MIPI driver */
#define LV_USE_GENERIC_MIPI 1
#define LV_USE_ST7796 1

#define LV_FONT_MONTSERRAT_28 1
#define LV_BUILD_EXAMPLES 0

#endif /* LV_CONF_H */
