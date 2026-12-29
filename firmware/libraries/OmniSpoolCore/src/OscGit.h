#ifndef OSC_GIT_H
#define OSC_GIT_H

#include "OscFeatures.h"
#include "OscInflate.h"
#include "OscSha1.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#if OSC_DATA_PROJECTS
// Single objects of a repository over HTTP
// gitprotocol-v2, gitprotocol-pack, gitformat-pack of git-scm.com
namespace osc::git {

using Id = Sha1::Sum; // 20 bytes

enum class Type : std::uint8_t { Commit = 1, Tree = 2, Blob = 3, Delta = 7 };

Id idOf(Type type, std::string_view content);
Sha1 idOf(Type type, std::size_t size); // the content follows
std::string toHex(std::string_view id); // lower case, as in URLs

// ---- Requests, bodies of a POST

std::string mainRequest();
// The commit of branch main; false: not told
bool mainFrom(std::string_view answer, Id *commit);

// What the answer leaves out, unless asked for
enum class Without { Nothing, Blobs, Trees };
// ids: 20 bytes each
std::string fetchRequest(const std::vector<std::string_view> &ids, Without without);

// ---- Objects

struct Commit
{
    Id tree{};
    std::string date; // 2026-12-04T14:42:53Z
};
bool parseCommit(std::string_view content, Commit *out);

struct TreeEntry
{
    bool isFolder = false; // else a file
    std::string_view name, id;
};
// Links are left out; false: damaged
bool eachEntry(std::string_view tree, const std::function<void(const TreeEntry &)> &take);

// What the delta makes of base
bool applyDelta(std::string_view base, std::string_view delta, std::size_t most, std::string *out);

// Reads the answer to fetchRequest() in pieces
class Answer
{
public:
    struct Object
    {
        Type type = Type::Blob;
        Id base{}; // of a delta
        std::string content;
    };
    // Objects may come in any order; false: stop
    using Take = std::function<bool(Object *object)>;

    // most: bytes of one object
    Answer(Unpacker *unpacker, std::size_t most, Take take);

    // false: damaged, too large, refused or stopped
    bool feed(const char *data, std::size_t size);
    bool isComplete() const { return m_state == State::End; }

private:
    enum class State { Head, Size, Base, Content, End, Bad };

    bool line(); // before the pack
    bool pack(const char *data, std::size_t size);
    bool begin();
    bool ended();

    Unpacker *m_unpacker;
    std::size_t m_most;
    Take m_take;
    std::string m_line; // length, then what is collected
    std::size_t m_left = 0;
    char m_band = 0;
    bool m_inPack = false;
    State m_state = State::Head;
    std::string m_head;
    std::uint32_t m_objects = 0; // still to come
    std::uint64_t m_size = 0;
    int m_bits = 0;
    Object m_object;
};

} // namespace osc::git
#endif // OSC_DATA_PROJECTS

#endif // OSC_GIT_H
