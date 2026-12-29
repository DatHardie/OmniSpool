#ifndef OSC_ORIGINALSUPDATE_H
#define OSC_ORIGINALSUPDATE_H

#include "OscDataLoader.h"
#include "OscGit.h"
#include "OscOriginals.h"
#include "OscTar.h"
#include "OscTextStore.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace osc::originals {

// Servers of the projects
inline constexpr char ArchivesUrl[] = "https://codeload.github.com/";
inline constexpr char GitUrl[] = "https://github.com/";
inline constexpr char FilesUrl[] = "https://raw.githubusercontent.com/";

const char *repository(Kind kind); // "owner/name"

struct Source;

// Loads the new files of a project
class Update : public database::Loader
{
public:
    // have: date of a built-in list, maybe empty
    // id: 16 random bytes for a new file
    // commit: 40 hex digits; empty: the newest one
    Update(Kind kind, Store store, std::unique_ptr<Unpacker> unpacker, std::string have, Bytes id, std::string commit);

    Next start() override;
    bool data(const char *data, std::size_t size) override;
    Next fetched() override;
    void keep() override;
    std::vector<Next> ahead(std::size_t count) const override;
    bool changed() const override { return m_changed; }
    const std::string &date() const override { return m_date; }

private:
    enum class State { Idle, Archive, Main, Trees, Compare, Contents, Single, Save };

    // What changed; the rest stays in m_old
    struct Dir
    {
        std::string_view path, id;
        std::uint32_t first = 0, count = 0; // of m_files
        bool isComplete = true;             // with all below
    };
    struct File
    {
        const char *text; // git's id, length, name
        std::uint32_t dir = 0;
        std::uint32_t at = 0, uid = 0; // as in the index
        std::uint32_t size : 30, isPacked : 1, isOld : 1;

        explicit File(const char *t, std::uint32_t d) : text(t), dir(d), size(0), isPacked(0), isOld(0) {}

        std::string_view id() const { return {text, std::tuple_size<git::Id>::value}; }
        std::string_view name() const
        {
            const char *const end = text + id().size();
            return {end + 1, static_cast<unsigned char>(*end)};
        }
        bool isMissing() const { return at == 0 || isOld; }
    };

    Next fail(const char *code);
    Next work(State state);
    Next finished(bool changed);
    Next fetch(State state, std::string url, std::size_t bytes);
    void clear();

    // From the archive
    Next archive();
    TarReader::Want ask(const TarReader::Entry &entry);
    bool take(const TarReader::Entry &entry, std::string *content);
    void nameFolders();

    // From git
    Next askGit(State state, const std::vector<std::string_view> &ids, git::Without without, std::size_t bytes);
    Next again(); // from the start, without the old files
    Next compareCommit(); // m_commit is known
    Next trees();
    bool takeObject(git::Answer::Object *object);
    void keepTree(std::string_view content);
    Next afterTrees();
    bool expand(); // false: too much
    bool resume(); // false: damaged
    Next compare();

    // Contents
    void order();
    void orderIds();
    Dir *dirOf(std::string_view path);
    template <typename Do>
    void eachWith(std::string_view id, Do what); // m_files
    std::vector<std::uint32_t> missing(std::size_t most) const;
    Next next();
    Next to(std::string url, std::size_t bytes) const;
    Next contents(const std::uint32_t *files, std::size_t count) const;
    Next single(const File &file) const;
    bool takeContents(); // false: not saved
    Next takeSingle();
    bool put(std::string_view id, std::string_view content, bool isPacked);

    bool openData();
    bool write(std::string_view content, std::uint32_t *at);
    template <typename Do>
    void eachFolder(Do what) const; // Dir or Index::Folder, sorted
    bool save(bool isComplete, const std::string &date);

    const Kind m_kind;
    const Source &m_source;
    Store m_store;
    std::unique_ptr<Unpacker> m_unpacker;
    const std::string m_pinned; // the commit to load, or empty
    const std::size_t m_archive; // its bytes; 0: only git
    const std::string m_have;
    const Bytes m_newId;
    State m_state = State::Idle;
    std::string m_date;
    bool m_changed = false;

    std::unique_ptr<Index> m_old; // empty: none that is usable
    std::vector<bool> m_kept;     // its folders that stay
    bool m_fresh = false;         // a new data file, m_old only stays
    git::Id m_commit{};
    git::Commit m_head; // of m_commit; date empty: not there

    std::unique_ptr<TarReader> m_tar;
    std::unique_ptr<git::Answer> m_answer;
    bool m_upToDate = false, m_tooMuch = false, m_saveFailed = false;
    std::string m_text; // small answers, a single file

    database::TextStore m_texts;
    std::vector<std::string_view> m_trees; // id, then entries; sorted
    std::vector<std::string_view> m_asked; // trees
    std::size_t m_received = 0;            // of those
    std::vector<std::uint32_t> m_waiting;  // folders without their tree
    // Without large blocks of memory
    std::deque<Dir> m_dirs;
    std::deque<File> m_files;
    std::vector<std::uint32_t> m_byId; // m_files
    std::map<std::string_view, std::uint32_t> m_places; // folders of the archive

    std::deque<git::Answer::Object> m_objects;
    std::size_t m_held = 0;  // bytes of those
    std::size_t m_group = 0; // files of one request
    std::uint32_t m_next = 0; // all before are there
    std::size_t m_left = 0;  // files still to load
    std::size_t m_done = 0, m_total = 0; // for the bar

    bool m_open = false;    // the data file
    bool m_canKeep = false; // the new contents are of use
    std::uint32_t m_used = 0, m_start = 0;
};

} // namespace osc::originals

#endif // OSC_ORIGINALSUPDATE_H
