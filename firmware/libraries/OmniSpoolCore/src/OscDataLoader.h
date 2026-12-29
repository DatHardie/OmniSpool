#ifndef OSC_DATALOADER_H
#define OSC_DATALOADER_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscText.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace osc::database {

// Of a POST with Next::body
inline constexpr const char *GitHeaders[][2] = {{"Content-Type", "application/x-git-upload-pack-request"},
                                                {"Accept", "application/x-git-upload-pack-result"},
                                                {"Git-Protocol", "version=2"}};

// Loads what is newer, for each source
// The caller fetches and stores
class Loader
{
public:
    // Files of the database, by name
    struct Store
    {
        std::function<bool(const std::string &name)> exists; // only for TigerTag
        // New content; the old file stays until commit()
        std::function<bool(const std::string &name)> begin;
        std::function<bool(std::string_view data)> write;
        std::function<bool()> commit;
        // Only for the originals:
        // Writes on from there; commit() ends it
        std::function<bool(const std::string &name, std::size_t at)> extend;
        // Part of a stored file; false: not there
        std::function<bool(const std::string &name, std::size_t at, std::size_t size, Bytes *out)> read;
    };

    struct Next
    {
        // Fetch: GET, data(), then fetched()
        // Work: only fetched(), again and again
        enum class Kind { Fetch, Work, Finished, Failed };
        enum class Packed { None, Zlib, Gzip }; // data() gets it unpacked
        Kind kind = Kind::Failed;
        std::string url;
        std::string body; // not empty: POST with GitHeaders
        Packed packed = Packed::None;
        bool asSent = false; // ask for gzip, data() gets it packed
        std::size_t bytes = 0; // as sent, maybe estimated; 0: unknown
        // The bar in bytes; total 0: unknown
        std::size_t done = 0, total = 0;
        std::size_t work = 0; // part of total after the download
        std::string code; // "bad_reply", "save_failed", "no_memory" or the caller's
        Text message;

        // The bar after so many bytes
        std::size_t doneAt(std::size_t got) const { return done + std::min(got, bytes); }
    };

    virtual ~Loader() = default;

    virtual Next start() = 0;
    // Next piece; false: enough, go on with fetched()
    virtual bool data(const char *data, std::size_t size) = 0;
    // At the file's end, or for more work
    virtual Next fetched() = 0;
    // Broken off: saves what is of use
    virtual void keep() {}
    // Requests after this one, to send meanwhile
    virtual std::vector<Next> ahead(std::size_t count) const
    {
        (void)count;
        return {};
    }

    // Once finished
    virtual bool changed() const = 0;
    virtual const std::string &date() const = 0; // of the data there now

protected:
    static Next failed(const char *code); // with its text
};

} // namespace osc::database

#endif // OSC_DATALOADER_H
