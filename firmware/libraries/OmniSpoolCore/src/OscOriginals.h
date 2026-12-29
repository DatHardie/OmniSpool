#ifndef OSC_ORIGINALS_H
#define OSC_ORIGINALS_H

#include "OscBambu.h"
#include "OscBytes.h"
#include "OscDatabase.h"
#include "OscFeatures.h"
#include "OscFiles.h"
#include "OscInflate.h"
#include "OscSha1.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if OSC_DATA_PROJECTS
// Files of the original projects, byte for byte
// Two per kind, on card and PC
// Data: head, then contents one after another
// Index: head, folders, files, UIDs, their SHA-1
// Numbers: 32 bits, low byte first
namespace osc::originals {

using database::Kind;

std::string dataName(Kind kind);  // originals/bambu.data
std::string indexName(Kind kind); // originals/bambu.index

inline constexpr std::uint32_t MaxCount = 100000; // files or folders
inline constexpr char PartialDate[] = "1970-01-01T00:00:00Z"; // the first load broke off

struct DataHead
{
    static constexpr std::size_t Size = 32;
    static constexpr std::size_t IdSize = 16;

    static std::string text(std::string_view id);
    static std::string_view id(std::string_view start); // empty: no such file
};

struct IndexHead
{
    static constexpr std::size_t Size = 92;

    Bytes data;         // id of the data file
    std::string date;   // of the commit
    Bytes commit;       // 20 bytes
    bool isComplete = false;
    std::uint32_t used = 0; // bytes of the data file
    std::uint32_t folders = 0, folderBytes = 0;
    std::uint32_t files = 0, fileBytes = 0;
    std::uint32_t uids = 0; // only Bambu Lab

    std::size_t filesAt() const { return Size + folderBytes; }
    std::size_t uidsAt() const { return filesAt() + fileBytes; }
    std::size_t sumAt() const { return uidsAt() + uids * std::size_t(8); }

    std::string text() const;
};
bool parseIndexHead(std::string_view start, IndexHead *out);

// Part of a file; false: not all there
using ReadPart = std::function<bool(const std::string &name, std::size_t at, std::size_t size, Bytes *out)>;

// Reads ahead, for many small parts
class Window
{
public:
    Window(ReadPart read, std::string name) : m_read(std::move(read)), m_name(std::move(name)) {}
    // Valid until the next call
    // Reads up to more, if that is larger
    bool get(std::size_t at, std::size_t size, std::size_t more, std::string_view *out);
    std::size_t end() const { return m_at + m_text.size(); }

private:
    ReadPart m_read;
    std::string m_name;
    std::size_t m_at = 0;
    Bytes m_text;
};

// Order of folders: a/b before "a b"
bool isBefore(std::string_view path, std::string_view other);

// What is where in the data file
class Index
{
public:
    struct Folder
    {
        std::string_view path, id; // git's id
        std::uint32_t at = 0, bytes = 0, count = 0; // its files
        bool isComplete = true;  // with all below
        bool hasContent = false; // of at least one file
    };
    struct File
    {
        std::string_view name, id;
        std::uint32_t at = 0;   // 0: not loaded yet
        std::uint32_t size = 0; // as stored
        std::uint32_t uid = 0;  // only Bambu Lab, first byte highest
        bool isPacked = false;  // gzip
        bool isOld = false;     // content of an earlier version
    };
    using Take = std::function<bool(const File &file)>; // false: enough

    Index(Kind kind, ReadPart read);

    // false: no files, or not usable
    bool open();
    const IndexHead &head() const { return m_head; }
    bool loadFolders();
    const std::vector<Folder> &folders() const { return m_folders; } // by isBefore()
    const Folder *folder(std::string_view path) const;
    // Valid during take; false: damaged
    bool files(const Folder &folder, const Take &take) const;
    // Those there; they point into text
    bool files(const Folder &folder, Bytes *text, std::vector<File> *out) const;
    // As stored; valid until the next call
    bool raw(const Folder &folder, std::string_view *out) const;
    // All files in order, with the check sum
    bool all(const std::function<void(const Folder &folder, const File &file)> &take) const;

    // Appends one file as stored
    static void put(const File &file, bool hasUid, std::string *out);
    static std::size_t sizeOf(std::size_t name, bool hasUid);
    static void put(const Folder &folder, std::string *out);
    static void put(std::uint32_t uid, std::uint32_t at, std::string *out);

private:
    bool parse(const Folder &folder, std::string_view text, const Take &take) const;

    Kind m_kind;
    ReadPart m_read;
    IndexHead m_head;
    Bytes m_text; // of the folders
    std::vector<Folder> m_folders;
    mutable Window m_window;
};

// Uses what the loader has stored
class Reader : public Files
{
public:
    using NewUnpacker = std::function<std::unique_ptr<Unpacker>()>;

    Reader(Kind kind, ReadPart read, NewUnpacker unpacker);

    // Again after changes; false: nothing usable there
    bool open();
    bool isComplete() const { return m_index.head().isComplete; }

    const std::string &date() const override { return m_index.head().date; }
    // Only those with files; read when needed
    const std::vector<std::string> &folders() const override;
    bool each(std::string_view folder, const Take &take) const override;
    bool read(std::string_view path, const Piece &take) const override;

    // Bambu Lab; Kept: not readable
    // Twice the same: the first in Python's order
    bambu::Found find(const std::string &uid, bambu::Dump *dump) const;

private:
    bool load() const;
    bool content(const Index::File &file, const Piece &take) const;

    Kind m_kind;
    ReadPart m_read;
    NewUnpacker m_newUnpacker;
    mutable Index m_index;
    mutable Window m_data;
    mutable bool m_loaded = false;
    mutable std::vector<std::string> m_folders;
};

} // namespace osc::originals
#endif // OSC_DATA_PROJECTS

#endif // OSC_ORIGINALS_H
