#include "OscTigerDbUpdate.h"

#if OSC_DATA_BRANCH
#include "OscStrings.h"

#include <algorithm>
#include <utility>

namespace osc::tigerdb {
namespace {

constexpr std::size_t MaxSmallFile = 512 * 1024; // the tables take up to 54 KB
constexpr std::size_t MaxBrandFile = 32 * 1024 * 1024;

bool hasProducts(const Tables &tables)
{
    return std::any_of(tables.files.begin(), tables.files.end(), [](const BrandFile &f) { return f.products > 0; });
}

} // namespace

Update::Update(JsonParser parse, Store store, Tables current)
    : m_parse(std::move(parse)), m_store(std::move(store)), m_old(std::move(current))
{
}

Update::Next Update::fetch(State state, const std::string &path, std::size_t bytes)
{
    m_state = state;
    m_text.clear();
    m_size = 0;
    m_tooLong = false;
    m_limit = state == State::Products ? bytes : MaxSmallFile;
    Next next;
    next.kind = Next::Kind::Fetch;
    next.url = SourceUrl + path;
    next.bytes = bytes;
    next.done = m_done;
    next.total = m_total;
    return next;
}

Update::Next Update::fail(const char *code)
{
    m_state = State::Idle;
    m_reader.reset();
    Next next;
    next.code = code;
    next.message = code == std::string("save_failed")
                       ? OSC_TR("TigerDb", "The TigerTag data could not be saved.")
                       : OSC_TR("TigerDb", "The TigerTag data on the internet is incomplete. Try again later.");
    return next;
}

Update::Next Update::start()
{
    m_new = {};
    m_changed = m_saveFailed = false;
    m_wanted.clear();
    m_next = m_done = m_total = 0;
    return fetch(State::Manifest, "manifest.json", 0);
}

bool Update::data(const char *data, std::size_t size)
{
    if (m_state == State::Idle || size > m_limit - m_size) {
        m_tooLong = true;
        return false;
    }
    m_size += size;
    if (m_state != State::Products) {
        m_text.append(data, size);
        return true;
    }
    m_hash.add({data, size});
    return m_reader->feed(data, size);
}

Update::Next Update::fetched()
{
    const State state = m_state;
    if (state == State::Idle)
        return {};
    if (m_saveFailed)
        return fail("save_failed");
    if (m_tooLong)
        return fail("bad_reply");
    if (state == State::Manifest) {
        JsonObject manifest;
        if (!m_parse(m_text, &manifest))
            return fail("bad_reply");
        m_new.date = stringAt(manifest, "generatedAt");
        const std::string files = memberText(m_text, "files");
        const auto entry = [&](const char *name, Entry *e) {
            JsonObject o;
            if (!m_parse(memberText(files, name), &o))
                return false;
            e->sha256 = stringAt(o, "sha256");
            e->bytes = std::size_t(std::max(intAt(o, "bytes"), 0));
            return e->sha256.size() == 64 && e->bytes > 0;
        };
        if (m_new.date.size() < 10 || m_new.date.size() > 32 || !entry("id_catalog.json", &m_catalog)
            || !entry("id_material.json", &m_materials) || !entry("id_aspect.json", &m_aspects)
            || !entry("id_brand.json", &m_brands))
            return fail("bad_reply");
        if (m_old.isValid() && m_new.date <= m_old.date && hasBrandFiles(m_old, m_store.exists)) {
            m_new = m_old;
            m_state = State::Idle;
            Next next;
            next.kind = Next::Kind::Finished;
            return next;
        }
        return fetch(State::Files, sourceName(Source::Files), 0);
    }
    if (state == State::Products) {
        BrandFile &file = m_new.files[m_wanted[m_next]];
        if (m_size != file.bytes || !equalNoCase(toHex(m_hash.result()), file.sha256) || !m_reader->isComplete())
            return fail("bad_reply");
        // Other fields than today: keep the products
        const BrandFile *old = m_old.file(file.brand);
        if (m_products == 0 && m_reader->hasUnreadable() && old && old->products > 0)
            return fail("bad_reply");
        if (!m_store.commit())
            return fail("save_failed");
        file.products = m_products;
        m_done += file.bytes;
        ++m_next;
        return nextBrand();
    }
    return table(state);
}

Update::Next Update::table(State state)
{
    const Source source = state == State::Files       ? Source::Files
                          : state == State::Materials ? Source::Materials
                          : state == State::Aspects   ? Source::Aspects
                                                      : Source::Brands;
    const Entry &e = state == State::Materials ? m_materials : state == State::Aspects ? m_aspects : m_brands;
    if (state != State::Files && (m_text.size() != e.bytes || !equalNoCase(toHex(sha256(m_text)), e.sha256)))
        return fail("bad_reply");
    Tree tree;
    // Files of another version than the manifest
    if (!tree.parseJson(&m_text) || (state == State::Files && tree.root()["sourceSha256"].text() != m_catalog.sha256)
        || !addRows(source, tree.root(), &m_new))
        return fail("bad_reply");
    switch (state) {
    case State::Files:
        return fetch(State::Materials, sourceName(Source::Materials), m_materials.bytes);
    case State::Materials:
        return fetch(State::Aspects, sourceName(Source::Aspects), m_aspects.bytes);
    case State::Aspects:
        return fetch(State::Brands, sourceName(Source::Brands), m_brands.bytes);
    default:
        break;
    }
    if (!m_new.isValid() || m_new.files.empty())
        return fail("bad_reply");
    for (std::size_t i = 0; i < m_new.files.size(); ++i) {
        BrandFile &f = m_new.files[i];
        const BrandFile *old = m_old.file(f.brand);
        if (old && old->sha256 == f.sha256 && m_store.exists(fileName(f.brand))) {
            f.products = old->products;
            continue;
        }
        if (f.bytes == 0 || f.bytes > MaxBrandFile)
            return fail("bad_reply");
        m_wanted.push_back(i);
        m_total += f.bytes;
    }
    return nextBrand();
}

Update::Next Update::nextBrand()
{
    if (m_next >= m_wanted.size())
        return finish();
    const BrandFile &file = m_new.files[m_wanted[m_next]];
    m_products = 0;
    m_hash = {};
    m_saveFailed = !m_store.begin(fileName(file.brand));
    if (m_saveFailed)
        return fail("save_failed");
    m_reader = std::make_unique<ProductReader>(file.brand, [this](const Product &p) {
        ++m_products;
        m_saveFailed = !m_store.write(productLine(p));
        return !m_saveFailed;
    });
    return fetch(State::Products, "brands/" + file.source, file.bytes);
}

Update::Next Update::finish()
{
    if (!hasProducts(m_new))
        return fail("bad_reply");
    if (!m_store.begin(IndexName) || !m_store.write(tablesText(m_new)) || !m_store.commit())
        return fail("save_failed");
    m_state = State::Idle;
    m_reader.reset();
    m_changed = true;
    Next next;
    next.kind = Next::Kind::Finished;
    next.done = m_done;
    next.total = m_total;
    return next;
}

void Update::keep()
{
    if (m_next == 0 || m_changed)
        return; // nothing new
    Tables part = m_new;
    part.date = m_old.isValid() ? m_old.date : PartialDate;
    // Not loaded: the old entry, its file stays
    std::vector<std::size_t> missing(m_wanted.begin() + std::ptrdiff_t(m_next), m_wanted.end());
    for (auto it = missing.rbegin(); it != missing.rend(); ++it) {
        const BrandFile *old = m_old.file(part.files[*it].brand);
        if (old)
            part.files[*it] = *old;
        else
            part.files.erase(part.files.begin() + std::ptrdiff_t(*it));
    }
    m_next = 0;
    if (!hasProducts(part))
        return;
    if (m_store.begin(IndexName) && m_store.write(tablesText(part)))
        m_store.commit();
}

} // namespace osc::tigerdb
#endif // OSC_DATA_BRANCH
