#ifndef OSC_TIGERDBUPDATE_H
#define OSC_TIGERDBUPDATE_H

#include "OscJson.h"
#include "OscJsonList.h"
#include "OscSha256.h"
#include "OscText.h"
#include "OscTigerDb.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace osc::tigerdb {

// Loads what the source changed
// The caller fetches and stores; index last
class Update
{
public:
    // Files of the database, by name
    struct Store
    {
        std::function<bool(const std::string &name)> exists;
        // New content; the old file stays until commit()
        std::function<bool(const std::string &name)> begin;
        std::function<bool(std::string_view data)> write;
        std::function<bool()> commit;
    };

    struct Next
    {
        enum class Kind { Fetch, Finished, Failed };
        Kind kind = Kind::Failed;
        std::string url;       // GET, then data() and fetched()
        bool packed = false;   // a zlib stream, data() unpacked
        std::size_t bytes = 0; // expected, 0: unknown
        std::size_t done = 0;  // bytes of the brand files
        std::size_t total = 0;
        std::string code; // "bad_reply", "save_failed" or the caller's
        Text message;
    };

    // current: may be empty
    Update(JsonParser parse, Store store, Tables current);

    Next start();
    // Next piece of the file; false: stop, fetched()
    bool data(const char *data, std::size_t size);
    Next fetched();
    // Broken off: indexes what is there
    // The next update goes on; not after Finished
    void keep();

    // Once finished
    const Tables &tables() const { return m_new; }
    bool changed() const { return m_changed; }

private:
    enum class State { Idle, Manifest, Files, Materials, Aspects, Brands, Products };

    Next fetch(State state, const std::string &path, std::size_t bytes);
    Next table(State state);
    Next nextBrand();
    Next finish();
    Next fail(const char *code);
    bool hasAll() const;

    JsonParser m_parse;
    Store m_store;
    Tables m_old;
    Tables m_new;
    State m_state = State::Idle;
    bool m_changed = false;
    std::string m_text; // small files
    std::size_t m_limit = 0;
    std::size_t m_size = 0;
    bool m_tooLong = false;
    // From the manifest
    struct Entry
    {
        std::string sha256;
        std::size_t bytes = 0;
    };
    Entry m_catalog, m_materials, m_aspects, m_brands;
    // Brand files to load
    std::vector<std::size_t> m_wanted;
    std::size_t m_next = 0;
    std::size_t m_done = 0, m_total = 0;
    std::unique_ptr<JsonList> m_list;
    Sha256 m_hash;
    int m_products = 0;
    bool m_unreadable = false; // a filament of the brand file
    bool m_saveFailed = false;
};

} // namespace osc::tigerdb

#endif // OSC_TIGERDBUPDATE_H
