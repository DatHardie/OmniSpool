#if defined(ARDUINO_ARCH_ESP32)
#include "OsdKdf.h"

#include <atomic>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sodium.h"

namespace osd {

namespace {

constexpr std::uint32_t StackBytes = 8192;

enum class Stage { Free, Running, Finished };
std::atomic<Stage> g_stage{Stage::Free};
// Of the task while it runs
osc::Bytes g_passphrase, g_salt, g_key;
osc::pwexport::Cost g_cost = {0, 0};

void run(void *)
{
    osc::Bytes key(osc::pwexport::KeyBytes, '\0');
    if (g_salt.size() != crypto_pwhash_SALTBYTES
        || crypto_pwhash(reinterpret_cast<unsigned char *>(key.data()), key.size(), g_passphrase.data(),
                         g_passphrase.size(), reinterpret_cast<const unsigned char *>(g_salt.data()),
                         static_cast<unsigned long long>(g_cost.passes), g_cost.memory,
                         crypto_pwhash_ALG_ARGON2ID13) != 0)
        key.clear();
    osc::wipe(&g_passphrase);
    g_key = std::move(key);
    g_stage = Stage::Finished;
    vTaskDelete(nullptr);
}

bool start(const osc::Bytes &passphrase, const osc::Bytes &salt, osc::pwexport::Cost cost)
{
    if (g_stage != Stage::Free)
        return false;
    g_passphrase = passphrase;
    g_salt = salt;
    g_cost = cost;
    g_stage = Stage::Running;
    // Above the idle task, which takes half the time
    // Below loop(): the reader stays in time
    if (xTaskCreatePinnedToCore(run, "kdf", StackBytes, nullptr, ReaderPriority - 1, nullptr, 1) != pdPASS) {
        osc::wipe(&g_passphrase);
        g_stage = Stage::Finished; // without a key
    }
    return true;
}

bool done(osc::Bytes *key)
{
    if (g_stage != Stage::Finished)
        return false;
    *key = std::move(g_key);
    g_key.clear();
    g_stage = Stage::Free;
    return true;
}

} // namespace

Kdf backgroundKdf()
{
    return {start, done};
}

} // namespace osd
#endif
