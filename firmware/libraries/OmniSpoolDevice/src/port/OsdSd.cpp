#if defined(ARDUINO_ARCH_ESP32)
#include "OsdSd.h"

#include <algorithm>
#include <cerrno>
#include <dirent.h>
#include <fcntl.h>
#include <mutex>
#include <sys/stat.h>
#include <utility>
#include <unistd.h>

#include "driver/sdmmc_host.h"
#include "esp_rom_crc.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

namespace osd {

namespace {

// ES3C40P specification V1.0, table 4.2
constexpr gpio_num_t Clk = GPIO_NUM_38, Cmd = GPIO_NUM_40, D0 = GPIO_NUM_39, D1 = GPIO_NUM_41, D2 = GPIO_NUM_48,
                     D3 = GPIO_NUM_47;
constexpr const char *Root = "/sd";
constexpr size_t MaxBytes = 8192; // a dump has 2269

std::recursive_mutex g_lock; // a mount closes the files of all tasks
sdmmc_card_t *g_card = nullptr;
unsigned g_mounts = 0;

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
    config.max_files = 4;
    esp_err_t error = esp_vfs_fat_sdmmc_mount(Root, &host, &slot, &config, &g_card);
    if (error == ESP_FAIL) // no file system, or a bad contact
        error = esp_vfs_fat_sdmmc_mount(Root, &host, &slot, &config, &g_card);
    ++g_mounts;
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

Storage::Read part(const std::string &path, std::size_t at, std::size_t size, osc::Bytes *content)
{
    content->clear();
    errno = 0;
    const int file = open((Root + path).c_str(), O_RDONLY);
    if (file < 0)
        return errno == ENOENT ? Storage::Read::Missing : Storage::Read::Failed;
    content->resize(size);
    std::size_t got = 0;
    ssize_t n = lseek(file, static_cast<off_t>(at), SEEK_SET) < 0 ? -1 : 1;
    while (got < size && n > 0 && (n = ::read(file, &(*content)[got], size - got)) > 0)
        got += static_cast<size_t>(n);
    close(file);
    content->resize(n < 0 ? 0 : got);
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
    bool full = n == 0 || (n < 0 && errno == ENOSPC); // 0: no room, too
    errno = 0;
    bool ok = size == content.size() && fsync(file) == 0;
    full = full || errno == ENOSPC;
    ok = close(file) == 0 && ok;
    if (ok && holds(path, content))
        return Storage::Written::Ok;
    unlink(name.c_str());
    return full ? Storage::Written::Full : Storage::Written::Failed;
}

// In pieces, beside the old file until whole
constexpr size_t BufferBytes = 4096;
int g_file = -1;
unsigned g_fileMount = 0;
std::string g_path;
osc::Bytes g_buffer;
std::uint32_t g_crc = 0;

std::string partOf(const std::string &path)
{
    return path + ".new";
}

// Of another mount: closed with it
bool isOpen()
{
    return g_file >= 0 && g_fileMount == g_mounts;
}

Storage::Written giveUp(bool full)
{
    if (isOpen())
        close(g_file);
    if (std::exchange(g_file, -1) >= 0 && g_fileMount == g_mounts)
        remove(partOf(g_path));
    return full ? Storage::Written::Full : Storage::Written::Failed;
}

std::string oldOf(const std::string &path)
{
    return path + ".old";
}

bool rename(const std::string &from, const std::string &to)
{
    return ::rename((Root + from).c_str(), (Root + to).c_str()) == 0;
}

// Power lost while commit() replaced the file
bool recover(const std::string &path)
{
    struct stat info;
    return stat((Root + path).c_str(), &info) != 0 && rename(oldOf(path), path);
}

Storage::Written begin(const std::string &path)
{
    giveUp(false);
    if (mount() != Storage::State::Ready)
        return Storage::Written::Failed;
    makeFolders(path);
    recover(path);
    g_path = path;
    g_buffer.clear();
    g_crc = 0;
    g_fileMount = g_mounts;
    errno = 0;
    g_file = open((Root + partOf(path)).c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    return g_file >= 0 ? Storage::Written::Ok : errno == ENOSPC ? Storage::Written::Full : Storage::Written::Failed;
}

Storage::Written writeBuffer()
{
    if (!isOpen())
        return giveUp(false);
    for (size_t size = 0; size < g_buffer.size();) {
        errno = 0;
        const ssize_t n = ::write(g_file, g_buffer.data() + size, g_buffer.size() - size);
        if (n <= 0) // 0: no room, too
            return giveUp(n == 0 || errno == ENOSPC);
        size += static_cast<size_t>(n);
    }
    g_crc = esp_rom_crc32_le(g_crc, reinterpret_cast<const std::uint8_t *>(g_buffer.data()), g_buffer.size());
    g_buffer.clear();
    return Storage::Written::Ok;
}

Storage::Written add(const char *data, std::size_t size)
{
    if (g_file < 0)
        return Storage::Written::Failed;
    g_buffer.append(data, size);
    return g_buffer.size() < BufferBytes ? Storage::Written::Ok : writeBuffer();
}

Storage::Written commit()
{
    if (g_file < 0)
        return Storage::Written::Failed;
    const Storage::Written written = writeBuffer();
    if (written != Storage::Written::Ok)
        return written;
    errno = 0;
    const bool synced = fsync(g_file) == 0;
    const bool full = errno == ENOSPC;
    const bool closed = close(std::exchange(g_file, -1)) == 0;
    std::uint32_t crc = 0;
    const Storage::Read back = pieces(partOf(g_path), [&crc](const char *data, std::size_t size) {
        crc = esp_rom_crc32_le(crc, reinterpret_cast<const std::uint8_t *>(data), size);
        return true;
    });
    if (synced && closed && back == Storage::Read::Ok && crc == g_crc) {
        // FAT renames onto no file
        remove(oldOf(g_path));
        const bool had = rename(g_path, oldOf(g_path));
        if (rename(partOf(g_path), g_path)) {
            if (had)
                remove(oldOf(g_path));
            return Storage::Written::Ok;
        }
        if (had)
            rename(oldOf(g_path), g_path);
    }
    remove(partOf(g_path));
    return full ? Storage::Written::Full : Storage::Written::Failed;
}

void drop()
{
    giveUp(false);
}

// One task at a time
template <typename Result, typename... Args>
std::function<Result(Args...)> locked(Result (*use)(Args...))
{
    return [use](Args... args) {
        const std::lock_guard<std::recursive_mutex> lock(g_lock);
        return use(std::forward<Args>(args)...);
    };
}

} // namespace

Storage sdStorage()
{
    return {locked(mount), locked(read), locked(write), locked(pieces), locked(part), locked(list),
            locked(remove), locked(begin), locked(add), locked(commit), locked(drop), locked(recover)};
}

} // namespace osd
#endif
