#ifndef OSC_MAKERS_H
#define OSC_MAKERS_H

#include "OscFeatures.h"
#include "OscFiles.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if OSC_DATA_PROJECTS
namespace osc::database {
class FilamentConverter;
}

// Makers of SpoolmanDB or of the OpenPrintTag database
// Equal to "manufacturers" of the converted file
// OpenPrintTag: packages in their brand's folder
namespace osc::makers {

// 0 or empty: unknown, or the source disagrees
struct Product
{
    std::string name, material, hex;
    int minTemp = 0, maxTemp = 0, minBed = 0, maxBed = 0;
    double density = 0;                         // g/cm³
    std::vector<int> weights;                   // g
    std::vector<double> diameters;              // mm
    std::vector<std::pair<int, double>> spools; // net weight, empty spool
};
struct Maker
{
    std::string name;
    std::vector<std::string> materials; // most products first
    std::vector<Product> products;      // by material and name
};

enum class Source { SpoolmanDb, OpenPrintTag };

// First the names, then any maker, in steps:
//   List list(source, files);
//   while (list.step() == Step::More) {} // names()
//   list.open(i);
//   while (list.step() == Step::More) {} // maker()
// From a UI: a few steps per frame
// Each parses 8 KB, or one JSON file,
// or reads one folder: 1.4 MB at most
class List
{
public:
    enum class Step { More, Done, Failed }; // Failed: not readable

    List(Source source, const Files &files); // files outlives it
    ~List();
    List(const List &) = delete;
    List &operator=(const List &) = delete;

    Step step();
    // Once the names are done; ends another one
    void open(std::size_t maker);

    const std::vector<std::string> &names() const { return m_names; }
    // Of open(); without products: nothing usable there
    const Maker &maker() const { return m_maker; }

private:
    enum class State { Names, Files, Add, Done, Failed };
    struct Job
    {
        std::string path;
        bool isFile = false, isForNames = false;
    };

    void restart(State state);
    void addFolders(std::string_view base, bool isForNames);
    bool load(const Job &job);
    void parse();
    void finishNames();
    bool find();

    Source m_source;
    const Files &m_files;
    State m_state = State::Names;
    std::unique_ptr<database::FilamentConverter> m_converter;
    std::vector<Job> m_jobs;
    std::size_t m_job = 0;
    // Of one folder, not parsed yet
    std::string m_path, m_texts, m_text;
    std::vector<std::size_t> m_ends;
    std::size_t m_next = 0;
    std::vector<std::string> m_names;
    std::vector<std::vector<std::string>> m_places; // files, or slugs of the brand
    std::vector<std::string> m_found;               // one per name found
    std::size_t m_group = 0;
    Maker m_maker;
};

} // namespace osc::makers
#endif // OSC_DATA_PROJECTS

#endif // OSC_MAKERS_H
