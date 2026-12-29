// LVGL heap in PSRAM, internal RAM for DMA
#if defined(ARDUINO_ARCH_ESP32)
#include "OsdMemory.h"

#include <lvgl.h>

#include <cstddef>
#include <cstdint>
#include <mutex>

#include "esp_heap_caps.h"
#include "mbedtls/platform.h"

namespace {
constexpr std::uint32_t Psram = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
constexpr std::uint32_t Internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

std::mutex g_listLock;
int g_lists = 0;
} // namespace

namespace osd {

ListMemory::ListMemory()
{
    const std::lock_guard<std::mutex> lock(g_listLock);
    if (g_lists++ == 0)
        heap_caps_malloc_extmem_enable(0);
}

ListMemory::~ListMemory()
{
    const std::lock_guard<std::mutex> lock(g_listLock);
    if (--g_lists == 0)
        heap_caps_malloc_extmem_enable(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL);
}

// Else loading leaves 12 KB internal RAM
void moveTls()
{
    mbedtls_platform_set_calloc_free(
        [](std::size_t count, std::size_t size) { return heap_caps_calloc_prefer(count, size, 2, Psram, Internal); },
        heap_caps_free);
}

} // namespace osd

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
