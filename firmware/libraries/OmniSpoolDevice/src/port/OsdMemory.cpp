// LVGL heap in PSRAM, internal RAM for DMA
#if defined(ARDUINO_ARCH_ESP32)
#include <lvgl.h>

#include <cstdint>

#include "esp_heap_caps.h"

namespace {
constexpr std::uint32_t Psram = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
constexpr std::uint32_t Internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
} // namespace

// LV_STDLIB_CUSTOM in extras/lv_conf.h
extern "C" {

void lv_mem_init(void) {}

void lv_mem_deinit(void) {}

lv_mem_pool_t lv_mem_add_pool(void *, size_t)
{
    return nullptr; // not supported
}

void lv_mem_remove_pool(lv_mem_pool_t) {}

void *lv_malloc_core(size_t size)
{
    return heap_caps_malloc_prefer(size, 2, Psram, Internal);
}

void *lv_realloc_core(void *p, size_t new_size)
{
    return heap_caps_realloc_prefer(p, new_size, 2, Psram, Internal);
}

void lv_free_core(void *p)
{
    heap_caps_free(p);
}

void lv_mem_monitor_core(lv_mem_monitor_t *) {}

lv_result_t lv_mem_test_core(void)
{
    return LV_RESULT_OK;
}

} // extern "C"
#endif
