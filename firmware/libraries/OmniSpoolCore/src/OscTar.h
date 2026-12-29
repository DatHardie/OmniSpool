#ifndef OSC_TAR_H
#define OSC_TAR_H

#include "OscFeatures.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#if OSC_DATA_PROJECTS
namespace osc {

// Reads git archive's tar (ustar, pax) in pieces
class TarReader
{
public:
    enum class Want { Skip, Content, Stop };
    struct Entry
    {
        std::string path;
        std::int64_t time = 0; // seconds since 1970; the commit
        bool isFile = false;   // else a folder or a link
    };
    using Ask = std::function<Want(const Entry &entry)>;
    // A whole file, may be changed; false: stop
    using Take = std::function<bool(const Entry &entry, std::string *content)>;

    TarReader(std::size_t maxFile, Ask ask, Take take) : m_max(maxFile), m_ask(std::move(ask)), m_take(std::move(take)) {}

    // false: damaged, too large or stopped
    bool feed(const char *data, std::size_t size);
    bool isComplete() const { return m_state == State::End; }
    const std::string &commit() const { return m_commit; } // empty: not told

private:
    enum class State { Head, Content, Pax, Skip, End, Bad };
    static constexpr std::size_t Block = 512;

    bool head();
    bool ended();
    bool pax();

    std::size_t m_max;
    Ask m_ask;
    Take m_take;
    State m_state = State::Head;
    std::string m_text; // header, or what is collected
    std::string m_longPath, m_commit;
    Entry m_entry;
    std::size_t m_left = 0, m_padding = 0;
    bool m_global = false; // pax values for the whole archive
};

// 2026-12-04T14:42:53Z
std::string utcText(std::int64_t seconds);

} // namespace osc
#endif // OSC_DATA_PROJECTS

#endif // OSC_TAR_H
