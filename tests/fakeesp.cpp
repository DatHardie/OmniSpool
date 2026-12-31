#include "fakeesp.h"

#include <QMessageAuthenticationCode>

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstring>
#include <deque>
#include <dirent.h>
#include <fcntl.h>
#include <filesystem>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <strings.h>
#include <thread>
#include <unistd.h>

// Not fakesdcard.h: these use the real files
struct sdStat : stat
{
};

FakeEsp &fakeEsp()
{
    static auto *esp = new FakeEsp; // tasks outlive main()
    return *esp;
}

namespace {

using Lock = std::lock_guard<std::recursive_mutex>;

std::int64_t realUs()
{
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
}

// Condition with the timeout of FreeRTOS
class Waiting
{
public:
    template <typename Ready, typename Then>
    bool take(TickType_t ticks, Ready ready, Then then)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        if (ticks == portMAX_DELAY)
            m_changed.wait(lock, ready);
        else if (!m_changed.wait_for(lock, std::chrono::milliseconds(ticks), ready))
            return false;
        then();
        return true;
    }
    template <typename Change>
    void change(Change change)
    {
        {
            const std::lock_guard<std::mutex> lock(m_mutex);
            change();
        }
        m_changed.notify_all();
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
};

} // namespace

// ---- FreeRTOS, never freed: tasks may still wait

struct FakeTask
{
    Waiting waiting;
    std::uint32_t notified = 0;
    UBaseType_t priority = 1;
};
struct FakeSemaphore
{
    Waiting waiting;
    bool given = false;
};
struct FakeStream
{
    Waiting waiting;
    std::size_t size = 0;
    std::deque<std::uint8_t> bytes;
};
struct FakeQueue
{
    Waiting waiting;
    std::size_t length = 0, itemSize = 0;
    std::deque<std::string> items;
};

namespace {
thread_local FakeTask *t_task = nullptr;

FakeTask *current()
{
    if (!t_task)
        t_task = new FakeTask;
    return t_task;
}
} // namespace

BaseType_t xTaskCreatePinnedToCore(void (*run)(void *), const char *name, std::uint32_t, void *data, UBaseType_t priority,
                                   TaskHandle_t *task, BaseType_t)
{
    if (fakeEsp().noTasks || fakeEsp().noTask == name)
        return pdFAIL;
    auto *created = new FakeTask;
    created->priority = priority;
    if (task)
        *task = created;
    ++fakeEsp().tasks;
    std::thread([run, data, created] {
        t_task = created;
        run(data);
        --fakeEsp().tasks;
    }).detach();
    return pdPASS;
}

BaseType_t xTaskCreatePinnedToCoreWithCaps(void (*run)(void *), const char *name, std::uint32_t stack, void *data,
                                           UBaseType_t priority, TaskHandle_t *task, BaseType_t core, UBaseType_t caps)
{
    {
        const Lock lock(fakeEsp().lock);
        fakeEsp().stackCaps[name] = caps;
    }
    return xTaskCreatePinnedToCore(run, name, stack, data, priority, task, core);
}

void vTaskDelete(TaskHandle_t) {}

void vTaskDeleteWithCaps(TaskHandle_t) {}

void vTaskDelay(TickType_t ticks)
{
    while (ticks == portMAX_DELAY)
        std::this_thread::sleep_for(std::chrono::hours(1));
    std::this_thread::sleep_for(std::chrono::milliseconds(ticks));
}

std::uint32_t ulTaskNotifyTake(BaseType_t clear, TickType_t ticks)
{
    FakeTask *task = current();
    std::uint32_t count = 0;
    task->waiting.take(ticks, [task] { return task->notified > 0; }, [&] {
        count = task->notified;
        task->notified = clear ? 0 : count - 1;
    });
    return count;
}

void xTaskNotifyGive(TaskHandle_t task)
{
    task->waiting.change([task] { ++task->notified; });
}

UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t)
{
    return 1234;
}

UBaseType_t uxTaskPriorityGet(TaskHandle_t task)
{
    return (task ? task : current())->priority;
}

void vTaskPrioritySet(TaskHandle_t task, UBaseType_t priority)
{
    (task ? task : current())->priority = priority;
}

SemaphoreHandle_t xSemaphoreCreateBinary()
{
    return new FakeSemaphore;
}

BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t ticks)
{
    return s->waiting.take(ticks, [s] { return s->given; }, [s] { s->given = false; });
}

BaseType_t xSemaphoreGive(SemaphoreHandle_t s)
{
    s->waiting.change([s] { s->given = true; });
    return pdTRUE;
}

StreamBufferHandle_t xStreamBufferCreate(std::size_t size, std::size_t)
{
    auto *stream = new FakeStream;
    stream->size = size;
    return stream;
}

std::size_t xStreamBufferBytesAvailable(StreamBufferHandle_t s)
{
    std::size_t size = 0;
    s->waiting.change([&] { size = s->bytes.size(); });
    return size;
}

std::size_t xStreamBufferSpacesAvailable(StreamBufferHandle_t s)
{
    return s->size - xStreamBufferBytesAvailable(s);
}

std::size_t xStreamBufferReceive(StreamBufferHandle_t s, void *data, std::size_t size, TickType_t ticks)
{
    std::size_t count = 0;
    s->waiting.take(ticks, [s] { return !s->bytes.empty(); }, [&] {
        count = std::min(size, s->bytes.size());
        std::copy_n(s->bytes.begin(), count, static_cast<std::uint8_t *>(data));
        s->bytes.erase(s->bytes.begin(), s->bytes.begin() + std::ptrdiff_t(count));
    });
    s->waiting.change([] {}); // the sender may go on
    return count;
}

// Waits until all fits, else sends a part
std::size_t xStreamBufferSend(StreamBufferHandle_t s, const void *data, std::size_t size, TickType_t ticks)
{
    const auto *bytes = static_cast<const std::uint8_t *>(data);
    std::size_t count = 0;
    s->waiting.take(ticks, [&] { return s->size - s->bytes.size() >= std::min(size, s->size); }, [] {});
    s->waiting.change([&] {
        count = std::min(size, s->size - s->bytes.size());
        s->bytes.insert(s->bytes.end(), bytes, bytes + count);
    });
    return count;
}

QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t itemSize)
{
    auto *queue = new FakeQueue;
    queue->length = length;
    queue->itemSize = itemSize;
    return queue;
}

BaseType_t xQueueSend(QueueHandle_t q, const void *item, TickType_t ticks)
{
    const bool sent = q->waiting.take(ticks, [q] { return q->items.size() < q->length; }, [&] {
        q->items.emplace_back(static_cast<const char *>(item), q->itemSize);
    });
    q->waiting.change([] {});
    return sent;
}

BaseType_t xQueueReceive(QueueHandle_t q, void *item, TickType_t ticks)
{
    return q->waiting.take(ticks, [q] { return !q->items.empty(); }, [&] {
        std::memcpy(item, q->items.front().data(), q->itemSize);
        q->items.pop_front();
    });
}

// ---- Arduino

std::int64_t esp_timer_get_time()
{
    return realUs() + fakeEsp().skippedUs;
}

std::uint32_t millis()
{
    return static_cast<std::uint32_t>(esp_timer_get_time() / 1000);
}

std::uint32_t micros()
{
    return static_cast<std::uint32_t>(esp_timer_get_time());
}

void delay(std::uint32_t ms)
{
    vTaskDelay(ms);
}

void pinMode(int pin, int)
{
    const Lock lock(fakeEsp().lock);
    fakeEsp().pwm.erase(pin);
}

void digitalWrite(int pin, int level)
{
    const Lock lock(fakeEsp().lock);
    if (!fakeEsp().pwm.count(pin)) // else ignored
        fakeEsp().pins[pin] = level;
}

// esp32-hal-ledc.c, clock of 40 MHz
bool ledcAttach(std::uint8_t pin, std::uint32_t hz, std::uint8_t bits)
{
    const Lock lock(fakeEsp().lock);
    if (!hz || !bits || bits > 14 || (std::uint64_t(hz) << bits) > 40000000 || !fakeEsp().pwm.emplace(pin, bits).second)
        return false;
    fakeEsp().pins[pin] = 0;
    return true;
}

bool ledcWrite(std::uint8_t pin, std::uint32_t duty)
{
    const Lock lock(fakeEsp().lock);
    const auto attached = fakeEsp().pwm.find(pin);
    if (attached == fakeEsp().pwm.end())
        return false;
    fakeEsp().pins[pin] = int(std::min(duty, 1u << attached->second));
    ++fakeEsp().dutyWrites;
    return true;
}

std::size_t Print::write(const std::uint8_t *data, std::size_t size)
{
    std::size_t n = 0;
    while (n < size && write(data[n]) == 1)
        ++n;
    return n;
}

std::size_t Print::print(const char *text)
{
    return write(reinterpret_cast<const std::uint8_t *>(text), std::strlen(text));
}

bool Preferences::begin(const char *space, bool readOnly)
{
    const Lock lock(fakeEsp().lock);
    if (readOnly && !fakeEsp().preferences.count(space)) // as the real one
        return false;
    m_space = space;
    m_readOnly = readOnly;
    fakeEsp().preferences[space];
    return true;
}

void Preferences::end()
{
    m_space.clear();
}

bool Preferences::isKey(const char *key)
{
    const Lock lock(fakeEsp().lock);
    return !m_space.empty() && fakeEsp().preferences[m_space].count(key) != 0;
}

bool Preferences::remove(const char *key)
{
    const Lock lock(fakeEsp().lock);
    return !m_space.empty() && !m_readOnly && fakeEsp().preferences[m_space].erase(key) != 0;
}

std::size_t Preferences::putBytes(const char *key, const void *data, std::size_t size)
{
    const Lock lock(fakeEsp().lock);
    if (m_space.empty() || m_readOnly)
        return 0;
    fakeEsp().preferences[m_space][key].assign(static_cast<const char *>(data), size);
    return size;
}

std::size_t Preferences::getBytesLength(const char *key)
{
    const Lock lock(fakeEsp().lock);
    return isKey(key) ? fakeEsp().preferences[m_space][key].size() : 0;
}

std::size_t Preferences::getBytes(const char *key, void *data, std::size_t size)
{
    const Lock lock(fakeEsp().lock);
    const std::size_t stored = getBytesLength(key);
    if (stored == 0 || stored > size)
        return 0;
    std::memcpy(data, fakeEsp().preferences[m_space][key].data(), stored);
    return stored;
}

std::size_t Preferences::putUInt(const char *key, std::uint32_t value)
{
    return putBytes(key, &value, sizeof value);
}

std::uint32_t Preferences::getUInt(const char *key, std::uint32_t fallback)
{
    std::uint32_t value = 0;
    return getBytes(key, &value, sizeof value) == sizeof value ? value : fallback;
}

std::size_t Preferences::putString(const char *key, const char *value)
{
    return putBytes(key, value, std::strlen(value));
}

std::string Preferences::getString(const char *key, const char *fallback)
{
    const Lock lock(fakeEsp().lock);
    return isKey(key) ? fakeEsp().preferences[m_space][key] : std::string(fallback);
}

// ---- System

void esp_restart()
{
    ++fakeEsp().restarts;
}

esp_err_t esp_core_dump_image_check()
{
    return fakeEsp().hasCoreDump ? ESP_OK : ESP_ERR_NOT_FOUND;
}

esp_err_t esp_core_dump_image_erase()
{
    fakeEsp().hasCoreDump = false;
    return ESP_OK;
}

void esp_fill_random(void *data, std::size_t size)
{
    static std::atomic<std::uint8_t> next{0};
    for (std::size_t i = 0; i < size; ++i)
        static_cast<std::uint8_t *>(data)[i] = ++next;
}

std::uint32_t esp_rom_crc32_le(std::uint32_t crc, const std::uint8_t *data, std::uint32_t size)
{
    crc = ~crc;
    for (std::uint32_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320U : 0);
    }
    return ~crc;
}

void *heap_caps_malloc(std::size_t size, std::uint32_t)
{
    return std::malloc(size);
}

void *heap_caps_malloc_prefer(std::size_t size, std::size_t, ...)
{
    return std::malloc(size);
}

void *heap_caps_calloc_prefer(std::size_t n, std::size_t size, std::size_t, ...)
{
    return std::calloc(n, size);
}

void *heap_caps_realloc_prefer(void *old, std::size_t size, std::size_t, ...)
{
    return std::realloc(old, size);
}

void heap_caps_free(void *memory)
{
    std::free(memory);
}

std::size_t heap_caps_get_free_size(std::uint32_t caps)
{
    return caps & MALLOC_CAP_SPIRAM ? fakeEsp().freePsram.load() : 100000;
}

std::size_t heap_caps_get_largest_free_block(std::uint32_t caps)
{
    return caps & MALLOC_CAP_SPIRAM ? fakeEsp().freePsram.load() : 50000;
}

int mbedtls_platform_set_calloc_free(void *(*allocate)(std::size_t, std::size_t), void (*)(void *))
{
    fakeEsp().tlsMalloc = allocate;
    return 0;
}

esp_err_t esp_task_wdt_reconfigure(const esp_task_wdt_config_t *config)
{
    fakeEsp().watchdog = *config;
    return ESP_OK;
}

void heap_caps_malloc_extmem_enable(std::size_t limit)
{
    fakeEsp().smallBlocks = limit;
}

namespace {
const esp_partition_t Running = {"app0"}, Other = {"app1"}, Files = {"spiffs"};
}

const esp_partition_t *esp_partition_find_first(esp_partition_type_t, esp_partition_subtype_t, const char *)
{
    return &Files;
}

esp_err_t esp_partition_read_raw(const esp_partition_t *, std::size_t, void *data, std::size_t size)
{
    std::memset(data, 0xFF, size);
    return ESP_OK;
}

const esp_partition_t *esp_ota_get_running_partition()
{
    return &Running;
}

const esp_partition_t *esp_ota_get_last_invalid_partition()
{
    return fakeEsp().wentBack ? &Other : nullptr;
}

esp_err_t esp_ota_get_state_partition(const esp_partition_t *, esp_ota_img_states_t *state)
{
    *state = fakeEsp().imageState;
    return ESP_OK;
}

// ---- NVS

namespace {
struct OpenNvs
{
    std::string space;
    bool readOnly = true;
};
std::map<nvs_handle_t, OpenNvs> g_nvs;
}

esp_err_t nvs_open(const char *space, nvs_open_mode_t mode, nvs_handle_t *handle)
{
    static nvs_handle_t last = 0;
    FakeEsp &esp = fakeEsp();
    const Lock lock(esp.lock);
    if (esp.nvsFails)
        return ESP_FAIL;
    if (mode == NVS_READONLY && !esp.nvs.count(space))
        return ESP_ERR_NVS_NOT_FOUND;
    esp.nvs[space];
    esp.nvsOpened.push_back(mode);
    g_nvs[*handle = ++last] = {space, mode == NVS_READONLY};
    return ESP_OK;
}

void nvs_close(nvs_handle_t handle)
{
    const Lock lock(fakeEsp().lock);
    g_nvs.erase(handle);
}

esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *data, std::size_t *size)
{
    const Lock lock(fakeEsp().lock);
    const auto &space = fakeEsp().nvs[g_nvs.at(handle).space];
    const auto it = space.find(key);
    if (it == space.end())
        return ESP_ERR_NVS_NOT_FOUND;
    if (data)
        std::memcpy(data, it->second.data(), std::min(*size, it->second.size()));
    *size = it->second.size();
    return ESP_OK;
}

esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *data, std::size_t size)
{
    const Lock lock(fakeEsp().lock);
    if (g_nvs.at(handle).readOnly || fakeEsp().nvsFull)
        return ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    fakeEsp().nvs[g_nvs.at(handle).space][key].assign(static_cast<const char *>(data), size);
    return ESP_OK;
}

esp_err_t nvs_erase_key(nvs_handle_t handle, const char *key)
{
    const Lock lock(fakeEsp().lock);
    return fakeEsp().nvs[g_nvs.at(handle).space].erase(key) ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}

esp_err_t nvs_commit(nvs_handle_t)
{
    return ESP_OK;
}

// ---- I2C, I2S, display bus

struct FakeBus
{
};
struct FakeChip
{
    int address;
};
struct FakeSound
{
};
struct FakeLcd
{
    esp_lcd_panel_io_spi_config_t config;
};

namespace {
esp_err_t transfer(int address, const std::vector<std::uint8_t> &sent, std::uint8_t *answer, std::size_t size)
{
    const Lock lock(fakeEsp().lock);
    std::vector<std::uint8_t> bytes(size);
    if (!fakeEsp().i2c || !fakeEsp().i2c(address, sent, &bytes))
        return ESP_ERR_TIMEOUT;
    std::copy_n(bytes.begin(), std::min(size, bytes.size()), answer);
    return ESP_OK;
}
}

void *i2cBusHandle(std::uint8_t)
{
    static FakeBus bus;
    return &bus;
}

esp_err_t i2c_master_probe(i2c_master_bus_handle_t, std::uint16_t address, int)
{
    return transfer(address, {}, nullptr, 0);
}

esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t, const i2c_device_config_t *config, i2c_master_dev_handle_t *device)
{
    *device = new FakeChip{config->device_address};
    return ESP_OK;
}

esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t device)
{
    delete device;
    return ESP_OK;
}

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t device, const std::uint8_t *data, std::size_t size, int)
{
    return transfer(device->address, {data, data + size}, nullptr, 0);
}

esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t device, const std::uint8_t *data, std::size_t size,
                                      std::uint8_t *answer, std::size_t answerSize, int)
{
    return transfer(device->address, {data, data + size}, answer, answerSize);
}

esp_err_t i2s_new_channel(const i2s_chan_config_t *, i2s_chan_handle_t *out, i2s_chan_handle_t *)
{
    *out = new FakeSound;
    return ESP_OK;
}

esp_err_t i2s_del_channel(i2s_chan_handle_t channel)
{
    delete channel;
    return ESP_OK;
}

esp_err_t i2s_channel_init_std_mode(i2s_chan_handle_t, const i2s_std_config_t *)
{
    return ESP_OK;
}

esp_err_t i2s_channel_enable(i2s_chan_handle_t)
{
    const Lock lock(fakeEsp().lock);
    return std::exchange(fakeEsp().soundOn, true) ? ESP_ERR_INVALID_STATE : ESP_OK;
}

esp_err_t i2s_channel_disable(i2s_chan_handle_t)
{
    const Lock lock(fakeEsp().lock);
    fakeEsp().soundOn = false;
    return ESP_OK;
}

esp_err_t i2s_channel_write(i2s_chan_handle_t, const void *data, std::size_t size, std::size_t *written, std::uint32_t)
{
    {
        const Lock lock(fakeEsp().lock);
        const auto *samples = static_cast<const std::int16_t *>(data);
        if (!fakeEsp().soundOn)
            return ESP_ERR_INVALID_STATE;
        fakeEsp().samples.insert(fakeEsp().samples.end(), samples, samples + size / 2);
    }
    *written = size;
    std::this_thread::sleep_for(std::chrono::microseconds(100)); // faster than the speaker
    return ESP_OK;
}

esp_err_t spi_bus_initialize(int, const spi_bus_config_t *, int)
{
    return ESP_OK;
}

esp_err_t esp_lcd_new_panel_io_spi(esp_lcd_spi_bus_handle_t, const esp_lcd_panel_io_spi_config_t *config,
                                   esp_lcd_panel_io_handle_t *io)
{
    *io = new FakeLcd{*config};
    return ESP_OK;
}

esp_err_t esp_lcd_panel_io_tx_param(esp_lcd_panel_io_handle_t, int command, const void *data, std::size_t size)
{
    const Lock lock(fakeEsp().lock);
    const auto *bytes = static_cast<const std::uint8_t *>(data);
    if (fakeEsp().lcd)
        fakeEsp().lcd(command, {bytes, bytes + size});
    return ESP_OK;
}

esp_err_t esp_lcd_panel_io_tx_color(esp_lcd_panel_io_handle_t io, int command, const void *data, std::size_t size)
{
    esp_lcd_panel_io_tx_param(io, command, data, size);
    io->config.on_color_trans_done(io, nullptr, io->config.user_ctx);
    return ESP_OK;
}

// ---- microSD card

struct sdmmc_card_t
{
};

namespace {
bool g_mounted = false;
std::string g_root;

// Empty: not on the card
std::string onDisk(const char *path)
{
    const std::string text = path;
    if (!g_mounted || text.rfind(g_root + '/', 0) != 0) {
        errno = ENOENT;
        return {};
    }
    if (fakeEsp().sdGone) {
        errno = EIO;
        return {};
    }
    return fakeEsp().sdDir + text.substr(g_root.size());
}

bool canChange()
{
    if (fakeEsp().sdBroken)
        errno = EIO;
    return !fakeEsp().sdBroken;
}
}

esp_err_t formatted(const esp_vfs_fat_mount_config_t *config)
{
    if (fakeEsp().sdFormats < 0 || config->allocation_unit_size != 32768)
        std::abort();
    if (fakeEsp().sdFormat != ESP_OK)
        return fakeEsp().sdFormat;
    ++fakeEsp().sdFormats;
    for (const auto &entry : std::filesystem::directory_iterator(fakeEsp().sdDir))
        std::filesystem::remove_all(entry.path());
    return ESP_OK;
}

esp_err_t sdmmc_get_status(sdmmc_card_t *)
{
    return fakeEsp().sdGone || fakeEsp().sdMount != ESP_OK ? ESP_ERR_TIMEOUT : ESP_OK;
}

esp_err_t esp_vfs_fat_sdmmc_mount(const char *root, const sdmmc_host_t *, const void *,
                                  const esp_vfs_fat_mount_config_t *config, sdmmc_card_t **card)
{
    static sdmmc_card_t only;
    ++fakeEsp().sdMounts;
    if (fakeEsp().sdGone)
        return ESP_ERR_TIMEOUT;
    if (fakeEsp().sdMount == ESP_FAIL && config->format_if_mount_failed && formatted(config) == ESP_OK)
        fakeEsp().sdMount = ESP_OK;
    if (fakeEsp().sdMount != ESP_OK)
        return fakeEsp().sdMount;
    g_mounted = true;
    g_root = root;
    *card = &only;
    return ESP_OK;
}

esp_err_t esp_vfs_fat_sdcard_unmount(const char *, sdmmc_card_t *)
{
    g_mounted = false;
    return ESP_OK;
}

esp_err_t esp_vfs_fat_sdcard_format_cfg(const char *, sdmmc_card_t *, esp_vfs_fat_mount_config_t *config)
{
    return g_mounted ? formatted(config) : ESP_ERR_INVALID_STATE;
}

int sdOpen(const char *path, int flags, int mode)
{
    const std::string name = onDisk(path);
    if (name.empty() || (flags & O_WRONLY && !canChange()))
        return -1;
    return ::open(name.c_str(), flags, mode);
}

ssize_t sdRead(int file, void *data, std::size_t size)
{
    if (fakeEsp().sdGone) {
        errno = EIO;
        return -1;
    }
    const ssize_t n = ::read(file, data, size);
    if (fakeEsp().sdFlips && n > 0)
        *static_cast<char *>(data) ^= 1;
    return n;
}

ssize_t sdWrite(int file, const void *data, std::size_t size)
{
    std::function<void()> onSdWrite;
    {
        const Lock lock(fakeEsp().lock);
        onSdWrite = fakeEsp().onSdWrite;
        fakeEsp().sdWrites.push_back(size);
    }
    if (onSdWrite)
        onSdWrite();
    std::size_t &room = fakeEsp().sdRoom;
    if (fakeEsp().sdGone || !canChange()) {
        errno = EIO;
        return -1;
    }
    if (size && room == 0) {
        if (fakeEsp().sdZero)
            return 0;
        errno = ENOSPC;
        return -1;
    }
    const ssize_t n = ::write(file, data, std::min(size, room));
    if (n > 0 && room != SIZE_MAX)
        room -= static_cast<std::size_t>(n);
    return n;
}

int sdSync(int)
{
    const int error = fakeEsp().sdGone || !canChange() ? EIO : fakeEsp().sdSyncError;
    if (error)
        errno = error;
    return error ? -1 : 0;
}

int sdUnlink(const char *path)
{
    const std::string name = onDisk(path);
    return name.empty() || !canChange() ? -1 : ::unlink(name.c_str());
}

int sdMakeDir(const char *path, int mode)
{
    const std::string name = onDisk(path);
    return name.empty() || !canChange() ? -1 : ::mkdir(name.c_str(), static_cast<mode_t>(mode));
}

// FAT: not onto an existing file
int sdRename(const char *from, const char *to)
{
    const std::string source = onDisk(from), target = onDisk(to);
    if (source.empty() || target.empty() || !canChange())
        return -1;
    int &failing = fakeEsp().sdFailingRename;
    if (failing > 0 && --failing == 0) {
        errno = EIO;
        return -1;
    }
    if (::access(target.c_str(), F_OK) == 0) {
        errno = EEXIST;
        return -1;
    }
    return ::rename(source.c_str(), target.c_str());
}

int sdStat(const char *path, struct sdStat *info)
{
    const std::string name = onDisk(path);
    return name.empty() ? -1 : ::stat(name.c_str(), info);
}

DIR *sdOpenDir(const char *path)
{
    const std::string name = onDisk(path);
    return name.empty() ? nullptr : ::opendir(name.c_str());
}

std::FILE *sdFile(const char *path, const char *mode)
{
    const std::string name = onDisk(path);
    return name.empty() ? nullptr : std::fopen(name.c_str(), mode);
}

int fakeBind(int socket, const sockaddr *address, socklen_t size)
{
    sockaddr_in any = {};
    std::memcpy(&any, address, std::min<std::size_t>(size, sizeof any));
    any.sin_port = 0;
    const int result = ::bind(socket, reinterpret_cast<const sockaddr *>(&any), sizeof any);
    socklen_t length = sizeof any;
    if (result == 0 && ::getsockname(socket, reinterpret_cast<sockaddr *>(&any), &length) == 0)
        fakeEsp().serverPort = ntohs(any.sin_port);
    return result;
}

// ---- Wi-Fi

const esp_event_base_t WIFI_EVENT = "WIFI_EVENT", IP_EVENT = "IP_EVENT";

namespace {
struct Handler
{
    esp_event_base_t base;
    std::int32_t id;
    esp_event_handler_t call;
};
std::vector<Handler> g_handlers;

esp_err_t wifiCall(const std::string &name)
{
    const Lock lock(fakeEsp().lock);
    fakeEsp().wifi.push_back(name);
    return !fakeEsp().wifiWorks || fakeEsp().wifiWorks(name) ? ESP_OK : ESP_FAIL;
}
}

void fakeEvent(esp_event_base_t base, std::int32_t id, void *data)
{
    const Lock lock(fakeEsp().lock);
    for (const Handler &h : g_handlers) {
        if (h.base == base && (h.id == id || h.id == ESP_EVENT_ANY_ID))
            h.call(nullptr, base, id, data);
    }
}

esp_err_t esp_event_loop_create_default()
{
    static bool made = false;
    return std::exchange(made, true) ? ESP_ERR_INVALID_STATE : ESP_OK;
}

esp_err_t esp_event_handler_register(esp_event_base_t base, std::int32_t id, esp_event_handler_t handler, void *)
{
    const Lock lock(fakeEsp().lock);
    g_handlers.push_back({base, id, handler});
    return ESP_OK;
}

esp_err_t esp_event_handler_unregister(esp_event_base_t base, std::int32_t id, esp_event_handler_t handler)
{
    const Lock lock(fakeEsp().lock);
    const auto same = [&](const Handler &h) { return h.base == base && h.id == id && h.call == handler; };
    const auto it = std::find_if(g_handlers.begin(), g_handlers.end(), same);
    if (it == g_handlers.end())
        return ESP_ERR_NOT_FOUND;
    g_handlers.erase(it);
    return ESP_OK;
}

struct esp_netif_t
{
};

esp_err_t esp_netif_init()
{
    return ESP_OK;
}

esp_netif_t *esp_netif_create_default_wifi_sta()
{
    static esp_netif_t station;
    return &station;
}

esp_err_t esp_netif_set_hostname(esp_netif_t *, const char *name)
{
    const Lock lock(fakeEsp().lock);
    fakeEsp().hostName = name;
    return ESP_OK;
}

char *esp_ip4addr_ntoa(const esp_ip4_addr_t *address, char *text, int size)
{
    in_addr in = {};
    in.s_addr = address->addr;
    return const_cast<char *>(inet_ntop(AF_INET, &in, text, static_cast<socklen_t>(size)));
}

esp_err_t esp_wifi_init(const wifi_init_config_t *config)
{
    return wifiCall(config->nvs_enable ? "init with flash" : "init");
}

esp_err_t esp_wifi_deinit()
{
    return wifiCall("deinit");
}

esp_err_t esp_wifi_set_storage(int)
{
    return wifiCall("storage");
}

esp_err_t esp_wifi_set_mode(int)
{
    return wifiCall("mode");
}

esp_err_t esp_wifi_start()
{
    return wifiCall("start");
}

esp_err_t esp_wifi_set_ps(wifi_ps_type_t type)
{
    return wifiCall(type == WIFI_PS_NONE ? "awake" : "asleep");
}

esp_err_t esp_wifi_get_channel(std::uint8_t *, wifi_second_chan_t *)
{
    return wifiCall("channel");
}

esp_err_t esp_wifi_scan_start(const wifi_scan_config_t *, bool)
{
    return wifiCall("scan");
}

esp_err_t esp_wifi_scan_get_ap_num(std::uint16_t *count)
{
    const Lock lock(fakeEsp().lock);
    *count = static_cast<std::uint16_t>(fakeEsp().networks.size());
    return ESP_OK;
}

esp_err_t esp_wifi_scan_get_ap_record(wifi_ap_record_t *record)
{
    const Lock lock(fakeEsp().lock);
    if (fakeEsp().networks.empty())
        return ESP_FAIL;
    *record = fakeEsp().networks.front();
    fakeEsp().networks.erase(fakeEsp().networks.begin());
    return ESP_OK;
}

esp_err_t esp_wifi_clear_ap_list()
{
    return wifiCall("clear");
}

esp_err_t esp_wifi_set_config(int, const wifi_config_t *config)
{
    const Lock lock(fakeEsp().lock);
    fakeEsp().wifiConfig = *config;
    fakeEsp().wifiSource = config;
    return wifiCall("config");
}

esp_err_t esp_wifi_connect()
{
    return wifiCall("connect");
}

esp_err_t esp_wifi_disconnect()
{
    return wifiCall("disconnect");
}

// ---- HTTP client

void mbedtls_x509_crt_init(mbedtls_x509_crt *chain)
{
    chain->used = false;
}

void mbedtls_x509_crt_free(mbedtls_x509_crt *chain)
{
    chain->used = false;
}

int mbedtls_x509_crt_parse(mbedtls_x509_crt *chain, const unsigned char *data, std::size_t size)
{
    const std::string text(reinterpret_cast<const char *>(data), size);
    // PEM has to end with a zero
    chain->used = !text.empty() && text.back() == '\0' && text.find("-----BEGIN CERTIFICATE-----") != std::string::npos;
    return chain->used ? 0 : -0x2180;
}

void mbedtls_ssl_conf_ca_chain(mbedtls_ssl_config *, mbedtls_x509_crt *chain, void *)
{
    fakeEsp().trustsOwn = chain->used;
}

esp_err_t esp_crt_bundle_attach(void *)
{
    return ESP_OK;
}

int fakeGetAddress(const char *host, const char *, const addrinfo *, addrinfo **address)
{
    const Lock lock(fakeEsp().lock);
    static addrinfo found;
    *address = &found;
    const auto &hosts = fakeEsp().hosts;
    return std::find(hosts.begin(), hosts.end(), host) != hosts.end() ? 0 : EAI_NONAME;
}

void fakeFreeAddress(addrinfo *) {}

struct esp_http_client
{
    FakeRequest request;
    FakeAnswer answer;
    esp_err_t (*onEvent)(esp_http_client_event_t *) = nullptr;
    esp_err_t (*attach)(void *) = nullptr;
    void *userData = nullptr;
    int timeoutMs = 0;
    std::size_t piece = 0, at = 0;
    bool open = false, waits = false; // for the body, then the server answers
    std::size_t number = 0; // of the request
    std::string unread; // came with the head, stays after close
};

namespace {

std::string verbOf(esp_http_client_method_t method)
{
    return method == HTTP_METHOD_POST     ? "POST"
           : method == HTTP_METHOD_PUT    ? "PUT"
           : method == HTTP_METHOD_PATCH  ? "PATCH"
           : method == HTTP_METHOD_DELETE ? "DELETE"
                                          : "GET";
}

} // namespace

esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config)
{
    const Lock lock(fakeEsp().lock);
    const auto text = [](const char *value) { return std::string(value ? value : ""); };
    auto *client = new esp_http_client;
    client->request.url = text(config->url);
    client->request.host = text(config->host);
    client->request.path = text(config->path);
    client->request.query = text(config->query);
    client->request.verb = verbOf(config->method);
    client->request.port = config->port;
    client->request.secure = config->transport_type == HTTP_TRANSPORT_OVER_SSL || client->request.url.rfind("https:", 0) == 0;
    client->onEvent = config->event_handler;
    client->attach = config->crt_bundle_attach;
    client->userData = config->user_data;
    client->timeoutMs = config->timeout_ms;
    ++fakeEsp().openClients;
    return client;
}

esp_err_t esp_http_client_cleanup(esp_http_client_handle_t client)
{
    const Lock lock(fakeEsp().lock);
    delete client;
    --fakeEsp().openClients;
    return ESP_OK;
}

esp_err_t esp_http_client_set_url(esp_http_client_handle_t client, const char *url)
{
    client->request.url = url;
    return ESP_OK;
}

esp_err_t esp_http_client_set_header(esp_http_client_handle_t client, const char *key, const char *value)
{
    client->request.headers[key] = value;
    return ESP_OK;
}

esp_err_t esp_http_client_set_method(esp_http_client_handle_t client, esp_http_client_method_t method)
{
    client->request.verb = verbOf(method);
    return ESP_OK;
}

esp_err_t esp_http_client_delete_header(esp_http_client_handle_t client, const char *key)
{
    client->request.headers.erase(key);
    return ESP_OK;
}

esp_err_t esp_http_client_get_header(esp_http_client_handle_t client, const char *key, char **value)
{
    const auto it = client->request.headers.find(key);
    *value = it == client->request.headers.end() ? nullptr : it->second.data();
    return ESP_OK;
}

esp_err_t esp_http_client_set_timeout_ms(esp_http_client_handle_t client, int ms)
{
    client->timeoutMs = ms;
    return ESP_OK;
}

esp_err_t esp_http_client_open(esp_http_client_handle_t client, int bodySize)
{
    FakeEsp &esp = fakeEsp();
    if (!client->open && client->request.secure) {
        const int now = ++esp.handshakes;
        if (now > esp.mostHandshakes)
            esp.mostHandshakes = now;
        std::this_thread::sleep_for(std::chrono::milliseconds(esp.handshakeMs));
        --esp.handshakes;
    }
    const Lock lock(esp.lock);
    client->answer = {};
    client->waits = esp.server && bodySize > 0;
    if (client->waits) {
        // see esp_http_client_fetch_headers()
    } else if (esp.server) {
        client->answer = esp.server(client->request);
    } else if (esp.answers.empty()) {
        client->answer.opened = ESP_ERR_HTTP_CONNECT;
    } else {
        client->answer = esp.answers.front();
        esp.answers.erase(esp.answers.begin());
    }
    client->piece = client->at = 0;
    if (client->answer.opened == ESP_OK && !client->unread.empty())
        client->answer.pieces.insert(client->answer.pieces.begin(), std::exchange(client->unread, {}));
    client->request.body.clear();
    client->request.announced = bodySize;
    if (!client->open)
        ++esp.connections;
    esp.trustsOwn = false;
    if (client->attach && client->request.secure)
        client->attach(nullptr);
    client->number = esp.requests.size();
    esp.requests.push_back(client->request);
    client->open = client->answer.opened == ESP_OK;
    return client->answer.opened;
}

int esp_http_client_write(esp_http_client_handle_t client, const char *data, int size)
{
    const Lock lock(fakeEsp().lock);
    fakeEsp().requests[client->number].body.append(data, static_cast<std::size_t>(size));
    return client->answer.error ? -1 : size;
}

std::int64_t esp_http_client_fetch_headers(esp_http_client_handle_t client)
{
    if (std::exchange(client->waits, false)) {
        const Lock lock(fakeEsp().lock);
        client->answer = fakeEsp().server(fakeEsp().requests[client->number]);
        client->open = client->answer.opened == ESP_OK;
        if (!client->open)
            return -1;
    }
    if (client->answer.headerResult < 0) {
        fakeEsp().skippedUs += client->timeoutMs * 1000LL;
        return client->answer.headerResult;
    }
    for (auto &[key, value] : client->answer.headers) {
        esp_http_client_event_t event = {HTTP_EVENT_ON_HEADER, client->userData, key.data(), value.data()};
        client->onEvent(&event);
    }
    return 0;
}

int esp_http_client_get_status_code(esp_http_client_handle_t client)
{
    return client->answer.status;
}

int esp_http_client_read(esp_http_client_handle_t client, char *data, int size)
{
    std::function<void()> onRead;
    {
        const Lock lock(fakeEsp().lock);
        onRead = fakeEsp().onRead;
    }
    if (onRead)
        onRead();
    if (client->piece == client->answer.pieces.size())
        return 0;
    const std::string &piece = client->answer.pieces[client->piece];
    if (piece.empty()) {
        ++client->piece;
        fakeEsp().skippedUs += client->timeoutMs * 1000LL;
        return -ESP_ERR_HTTP_EAGAIN;
    }
    fakeEsp().skippedUs += client->answer.pieceMs * 1000LL;
    const std::size_t n = std::min(static_cast<std::size_t>(size), piece.size() - client->at);
    std::memcpy(data, piece.data() + client->at, n);
    client->at += n;
    if (client->at == piece.size()) {
        ++client->piece;
        client->at = 0;
    }
    return static_cast<int>(n);
}

bool esp_http_client_is_complete_data_received(esp_http_client_handle_t client)
{
    return client->answer.complete && client->piece == client->answer.pieces.size();
}

int esp_http_client_get_errno(esp_http_client_handle_t client)
{
    return client->answer.error;
}

esp_err_t esp_http_client_get_and_clear_last_tls_error(esp_http_client_handle_t client, int *code, int *)
{
    *code = std::exchange(client->answer.tls, 0);
    return ESP_OK;
}

esp_err_t esp_http_client_close(esp_http_client_handle_t client)
{
    if (client->open && client->piece == 0 && client->at == 0 && !client->answer.pieces.empty())
        client->unread = client->answer.pieces.front();
    client->open = false;
    return ESP_OK;
}

esp_err_t esp_http_client_clear_response_buffer(esp_http_client_handle_t client)
{
    client->unread.clear();
    client->answer.pieces.clear();
    return ESP_OK;
}

// ---- Inflate, RFC 1951: stored blocks only

tinfl_status tinfl_decompress(tinfl_decompressor *s, const std::uint8_t *in, std::size_t *inSize, std::uint8_t *,
                              std::uint8_t *out, std::size_t *outSize, std::uint32_t flags)
{
    const std::size_t given = *inSize, room = *outSize;
    std::size_t used = 0, made = 0;
    const auto end = [&](tinfl_status status) {
        *inSize = used;
        *outSize = made;
        return status;
    };
    const auto collect = [&](int size) {
        while (s->headSize < size && used < given)
            s->head[s->headSize++] = in[used++];
        return s->headSize == size;
    };
    const bool zlib = flags & TINFL_FLAG_PARSE_ZLIB_HEADER;
    if (zlib && !s->begun) {
        if (!collect(2))
            return end(TINFL_STATUS_NEEDS_MORE_INPUT);
        if ((s->head[0] & 15) != 8 || (s->head[0] << 8 | s->head[1]) % 31 != 0 || s->head[1] & 32)
            return end(TINFL_STATUS_FAILED);
        s->begun = true;
        s->headSize = 0;
    }
    for (;;) {
        if (s->left > 0) {
            const std::size_t n = std::min({s->left, given - used, room - made});
            std::memcpy(out + made, in + used, n);
            for (std::size_t i = 0; i < n; ++i) {
                s->low = (s->low + out[made + i]) % 65521;
                s->high = (s->high + s->low + 1) % 65521;
            }
            used += n;
            made += n;
            s->left -= n;
            if (s->left > 0)
                return end(used == given ? TINFL_STATUS_NEEDS_MORE_INPUT : TINFL_STATUS_HAS_MORE_OUTPUT);
        }
        if (s->last && zlib) {
            if (!collect(4))
                return end(TINFL_STATUS_NEEDS_MORE_INPUT);
            const std::uint32_t low = (s->low + 1) % 65521;
            const std::uint8_t sum[] = {std::uint8_t(s->high >> 8), std::uint8_t(s->high), std::uint8_t(low >> 8), std::uint8_t(low)};
            return end(std::memcmp(sum, s->head, 4) == 0 ? TINFL_STATUS_DONE : TINFL_STATUS_ADLER32_MISMATCH);
        }
        if (s->last) {
            // The ROM keeps up to three bytes more
            const std::size_t ahead = std::min<std::size_t>(3, given - used);
            used += ahead;
            s->m_num_bits = static_cast<std::uint32_t>(ahead * 8 + 5);
            return end(TINFL_STATUS_DONE);
        }
        if (!collect(5))
            return end(TINFL_STATUS_NEEDS_MORE_INPUT);
        const unsigned size = s->head[1] | s->head[2] << 8, check = s->head[3] | s->head[4] << 8;
        if (s->head[0] > 1 || (size ^ check) != 0xFFFF)
            return end(TINFL_STATUS_FAILED);
        s->last = s->head[0] == 1;
        s->left = size;
        s->headSize = 0;
    }
}

// ---- PSA

namespace {
std::map<psa_key_id_t, std::string> g_keys;
}

psa_status_t psa_crypto_init()
{
    return PSA_SUCCESS;
}

psa_status_t psa_import_key(const psa_key_attributes_t *, const std::uint8_t *data, std::size_t size, psa_key_id_t *id)
{
    static psa_key_id_t last = 0;
    const Lock lock(fakeEsp().lock);
    if (size == 0)
        return -135; // PSA_ERROR_INVALID_ARGUMENT
    g_keys[*id = ++last].assign(reinterpret_cast<const char *>(data), size);
    return PSA_SUCCESS;
}

psa_status_t psa_mac_compute(psa_key_id_t id, psa_algorithm_t, const std::uint8_t *data, std::size_t size, std::uint8_t *mac,
                             std::size_t macSize, std::size_t *length)
{
    const Lock lock(fakeEsp().lock);
    const std::string &key = g_keys.at(id);
    const QByteArray result = QMessageAuthenticationCode::hash(
        QByteArray(reinterpret_cast<const char *>(data), qsizetype(size)), QByteArray::fromStdString(key),
        QCryptographicHash::Sha256);
    *length = std::min(macSize, static_cast<std::size_t>(result.size()));
    std::memcpy(mac, result.constData(), *length);
    return PSA_SUCCESS;
}

psa_status_t psa_destroy_key(psa_key_id_t id)
{
    const Lock lock(fakeEsp().lock);
    g_keys.erase(id);
    return PSA_SUCCESS;
}
