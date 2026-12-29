#ifndef OSC_TIGERDBUPDATE_H
#define OSC_TIGERDBUPDATE_H

#include "OscDataLoader.h"
#include "OscJson.h"
#include "OscJsonList.h"
#include "OscSha256.h"
#include "OscText.h"
#include "OscTigerDb.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#if OSC_DATA_PROJECTS
namespace osc::tigerdb {

// Loads what the source changed, index last
// The bar counts the brand files
class Update : public database::Loader
{
public:
    // current: may be empty
    Update(JsonParser parse, Store store, Tables current);

    Next start() override;
    bool data(const char *data, std::size_t size) override;
    Next fetched() override;
    // Indexes what is there for the next time
    // Not after Finished
    void keep() override;

    bool changed() const override { return m_changed; }
    const std::string &date() const override { return m_new.date; }

private:
    enum class State { Idle, Manifest, Files, Materials, Aspects, Brands, Products };

    Next fetch(State state, const std::string &path, std::size_t bytes);
    Next table(State state);
    Next nextBrand();
    Next finish();
    Next fail(const char *code);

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
#endif // OSC_DATA_PROJECTS

#endif // OSC_TIGERDBUPDATE_H
