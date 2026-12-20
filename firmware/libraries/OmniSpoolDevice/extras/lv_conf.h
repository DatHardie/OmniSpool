/* LVGL 9.6.1 settings; rest are defaults */
#ifndef LV_CONF_H
#define LV_CONF_H

/* Heap in PSRAM (src/port/OsdMemory.cpp), C library */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CUSTOM
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

/* ST7796S panel through the generic MIPI driver */
#define LV_USE_GENERIC_MIPI 1
#define LV_USE_ST7796 1

/* Noto Sans from OmniSpoolFont, see cmake/firmware.cmake */
#define LV_USE_TINY_TTF 1
#define LV_TINY_TTF_CACHE_GLYPH_CNT 256   /* per font, glyph pages: 195 */
#define LV_TINY_TTF_CACHE_KERNING_CNT 256 /* per font */
#define LV_BUILD_EXAMPLES 0

#endif /* LV_CONF_H */
