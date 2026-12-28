#ifndef OSD_DATAINBOX_H
#define OSD_DATAINBOX_H

#include "OsdDatabases.h"

#include <OmniSpoolCore.h>

#include <cstddef>
#include <functional>
#include <mutex>
#include <string>

namespace osd {

// Data files from the PC, packed blocks
// One task; progress() for any
class DataInbox
{
public:
    using Take = std::function<bool(const char *, std::size_t)>;
    // Takes a zlib stream; false: damaged, stopped
    using Unpacker = std::function<bool(const char *, std::size_t)>;

    struct Answer
    {
        const char *code = nullptr; // SP_ERR_*, null: fine
        std::string message;        // English
    };

    DataInbox(Storage storage, std::function<Unpacker(Take)> unpacker, DataClaim *claim)
        : m_storage(std::move(storage)), m_newUnpacker(std::move(unpacker)), m_claim(claim)
    {
    }
    ~DataInbox() { drop(); }
    DataInbox(const DataInbox &) = delete;
    DataInbox &operator=(const DataInbox &) = delete;

    // Gives up one that runs
    Answer begin(const std::string &name, std::size_t size, std::size_t packed, const std::string &sha256);
    // Another offset than offset(): not written
    // The last one saves; an error ends it
    Answer add(std::size_t offset, const char *data, std::size_t size);
    void drop(); // the old file stays
    bool runs() const { return m_unpack != nullptr; }
    std::size_t offset() const { return m_offset; }
    DataFromPc progress() const;

private:
    Answer end(const char *code, const char *message);
    Answer notWritten(Storage::Written written);
    bool take(const char *data, std::size_t size);

    Storage m_storage;
    std::function<Unpacker(Take)> m_newUnpacker;
    DataClaim *m_claim;
    Unpacker m_unpack;
    osc::Sha256 m_hash;
    osc::Bytes m_expected; // SHA-256
    std::size_t m_left = 0; // unpacked, still to come
    std::size_t m_packed = 0, m_offset = 0;
    Storage::Written m_written = Storage::Written::Ok;
    mutable std::mutex m_lock; // for m_progress
    DataFromPc m_progress;
};

} // namespace osd

#endif // OSD_DATAINBOX_H
