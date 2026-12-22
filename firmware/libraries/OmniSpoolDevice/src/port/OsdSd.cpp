#if defined(ARDUINO_ARCH_ESP32)
#include "OsdSd.h"

#include <algorithm>
#include <cerrno>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

namespace osd {

namespace {

// ES3C40P specification V1.0, table 4.2
constexpr gpio_num_t Clk = GPIO_NUM_38, Cmd = GPIO_NUM_40, D0 = GPIO_NUM_39, D1 = GPIO_NUM_41, D2 = GPIO_NUM_48,
                     D3 = GPIO_NUM_47;
constexpr const char *Root = "/sd";
constexpr size_t MaxBytes = 8192; // a dump has 2269

sdmmc_card_t *g_card = nullptr;

// No card detect: ask the card every time
Storage::State mount()
{
    if (g_card && sdmmc_get_status(g_card) == ESP_OK)
        return Storage::State::Ready;
    if (g_card)
        esp_vfs_fat_sdcard_unmount(Root, g_card);
    g_card = nullptr;
    const sdmmc_host_t host = SDMMC_HOST_DEFAULT(); // slot 1, 20 MHz
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.clk = Clk;
    slot.cmd = Cmd;
    slot.d0 = D0;
    slot.d1 = D1;
    slot.d2 = D2;
    slot.d3 = D3;
    slot.width = 4;
    esp_vfs_fat_mount_config_t config = VFS_FAT_MOUNT_DEFAULT_CONFIG();
    config.format_if_mount_failed = false; // never
    config.max_files = 2;
    esp_err_t error = esp_vfs_fat_sdmmc_mount(Root, &host, &slot, &config, &g_card);
    if (error == ESP_FAIL) // no file system, or a bad contact
        error = esp_vfs_fat_sdmmc_mount(Root, &host, &slot, &config, &g_card);
    if (error == ESP_OK)
        return Storage::State::Ready;
    g_card = nullptr;
    return error == ESP_FAIL ? Storage::State::NoFileSystem : Storage::State::NoCard;
}

Storage::Read read(const std::string &path, osc::Bytes *content)
{
    errno = 0;
    const int file = open((Root + path).c_str(), O_RDONLY);
    if (file < 0)
        return errno == ENOENT ? Storage::Read::Missing : Storage::Read::Failed;
    osc::Bytes bytes(MaxBytes + 1, '\0'); // one more: too long
    size_t size = 0;
    ssize_t n = 0;
    while (size < bytes.size() && (n = ::read(file, &bytes[size], bytes.size() - size)) > 0)
        size += static_cast<size_t>(n);
    close(file);
    if (n < 0 || size > MaxBytes) {
        osc::wipe(&bytes); // maybe a part of the key
        return Storage::Read::Failed;
    }
    bytes.resize(size);
    *content = std::move(bytes);
    return Storage::Read::Ok;
}

Storage::Read pieces(const std::string &path, const std::function<bool(const char *, std::size_t)> &take)
{
    errno = 0;
    const int file = open((Root + path).c_str(), O_RDONLY);
    if (file < 0)
        return errno == ENOENT ? Storage::Read::Missing : Storage::Read::Failed;
    osc::Bytes piece(4096, '\0');
    ssize_t n = 0;
    while ((n = ::read(file, &piece[0], piece.size())) > 0 && take(piece.data(), static_cast<size_t>(n))) {
    }
    osc::wipe(&piece); // maybe the key
    close(file);
    return n < 0 ? Storage::Read::Failed : Storage::Read::Ok;
}

Storage::Read list(const std::string &dir, std::size_t max, std::vector<std::string> *names)
{
    errno = 0;
    DIR *folder = opendir((Root + dir).c_str());
    if (!folder)
        return errno == ENOENT ? Storage::Read::Missing : Storage::Read::Failed;
    names->reserve(max);
    size_t oldest = 0;
    errno = 0;
    while (const dirent *entry = readdir(folder)) {
        if (entry->d_type == DT_DIR)
            continue;
        if (names->size() < max) {
            names->push_back(entry->d_name);
        } else {
            (*names)[oldest] = entry->d_name;
            oldest = (oldest + 1) % max;
        }
    }
    const bool failed = errno != 0;
    std::rotate(names->begin(), names->begin() + static_cast<std::ptrdiff_t>(oldest), names->end());
    closedir(folder);
    return failed ? Storage::Read::Failed : Storage::Read::Ok;
}

// Existing folders are no error
void makeFolders(const std::string &file)
{
    for (size_t at = file.find('/', 1); at != std::string::npos; at = file.find('/', at + 1))
        mkdir((Root + file.substr(0, at)).c_str(), 0777);
}

// Of any size
bool holds(const std::string &path, const osc::Bytes &content)
{
    std::size_t at = 0;
    bool same = true;
    const Storage::Read read = pieces(path, [&](const char *data, std::size_t size) {
        same = content.compare(at, size, data, size) == 0;
        at += size;
        return same;
    });
    return read == Storage::Read::Ok && same && at == content.size();
}

bool remove(const std::string &path)
{
    return unlink((Root + path).c_str()) == 0;
}

Storage::Written write(const std::string &path, const osc::Bytes &content, bool replace)
{
    makeFolders(path);
    const std::string name = Root + path;
    errno = 0;
    const int file = open(name.c_str(), O_WRONLY | O_CREAT | (replace ? O_TRUNC : O_EXCL), 0666);
    if (file < 0)
        return errno == ENOSPC ? Storage::Written::Full : Storage::Written::Failed;
    size_t size = 0;
    ssize_t n = 1;
    while (size < content.size() && (n = ::write(file, content.data() + size, content.size() - size)) > 0)
        size += static_cast<size_t>(n);
    const bool full = n < 0 && errno == ENOSPC;
    bool ok = size == content.size() && fsync(file) == 0;
    ok = close(file) == 0 && ok;
    if (ok && holds(path, content))
        return Storage::Written::Ok;
    unlink(name.c_str());
    return full ? Storage::Written::Full : Storage::Written::Failed;
}

} // namespace

Storage sdStorage()
{
    return {mount, read, write, pieces, list, remove};
}

} // namespace osd
#endif
