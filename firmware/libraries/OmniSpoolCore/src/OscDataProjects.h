#ifndef OSC_DATAPROJECTS_H
#define OSC_DATAPROJECTS_H

#include "OscDataLoader.h"
#include "OscTar.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if OSC_DATA_PROJECTS
// Databases straight from the original projects
// Same files as tools/parsers makes
namespace osc::database {

inline constexpr char ProjectsUrl[] = "https://codeload.github.com/";

// Makes our file from those of a project
class Converter
{
public:
    virtual ~Converter() = default;
    // path: without the folder around all
    virtual bool wants(std::string_view path) const = 0;
    // content may be changed; false: unusable
    virtual bool take(std::string_view path, std::string *content) = 0;
    // All read; number of steps, 0: nothing usable
    virtual std::size_t finish(const std::string &date, const std::string &commit) = 0;
    // Appends the next part of our file
    virtual void step(std::size_t number, std::string *out) = 0;
    // What it keeps, in bytes
    virtual std::size_t kept() const { return 0; }
};
std::unique_ptr<Converter> openSpoolConverter();
std::unique_ptr<Converter> openPrintTagConverter();

#if OSC_DATA_BRANCH
std::unique_ptr<Converter> bambuConverter();

struct Project
{
    const char *path;     // below ProjectsUrl
    std::size_t bytes;    // packed, 2026-12-28; the server does not tell
    std::size_t work;     // the rest, compared to them
    std::unique_ptr<Converter> (*converter)();
};

// Loads the archive of a project, if newer
class ProjectUpdate : public Loader
{
public:
    // name: our file; have: its date or empty
    ProjectUpdate(const Project &project, std::string name, Store store, std::string have);

    Next start() override;
    bool data(const char *data, std::size_t size) override;
    Next fetched() override;
    bool changed() const override { return m_changed; }
    const std::string &date() const override { return m_date; }

private:
    enum class State { Idle, Archive, Sort, Write };

    Next fail(const char *code);
    Next work(State state);
    TarReader::Want ask(const TarReader::Entry &entry);
    bool take(const TarReader::Entry &entry, std::string *content);

    const Project m_project;
    const std::string m_name;
    Store m_store;
    std::string m_have, m_date;
    State m_state = State::Idle;
    std::unique_ptr<TarReader> m_archive;
    std::unique_ptr<Converter> m_converter;
    std::size_t m_step = 0, m_steps = 0;
    std::string m_out; // not written yet
    bool m_upToDate = false, m_tooMuch = false, m_changed = false;
};
#endif // OSC_DATA_BRANCH

// Text that stays, in few large blocks
class TextStore
{
public:
    std::string_view keep(std::string_view text);
    std::size_t bytes() const { return m_bytes; }

private:
    static constexpr std::size_t Block = 32 * 1024;

    std::vector<std::unique_ptr<char[]>> m_blocks;
    std::size_t m_room = 0; // in the last one
    std::size_t m_bytes = 0;
};

// Folders in the order of Python's sorted paths
class Folders
{
public:
    std::uint32_t add(std::string_view path);
    // By number: its place in that order
    std::vector<std::uint32_t> places() const;

private:
    std::map<std::string, std::uint32_t> m_numbers; // '/' as NUL
    std::string m_last;
    std::uint32_t m_lastNumber = 0;
};

} // namespace osc::database
#endif // OSC_DATA_PROJECTS

#endif // OSC_DATAPROJECTS_H
