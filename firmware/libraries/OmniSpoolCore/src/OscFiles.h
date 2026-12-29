#ifndef OSC_FILES_H
#define OSC_FILES_H

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace osc {

// Files of an original project, however stored
class Files
{
public:
    virtual ~Files() = default;

    virtual const std::string &date() const = 0; // of the commit
    // Paths without '/' at the end
    // Sorted as in Python: a/b before "a b"
    // Valid until the next call
    virtual const std::vector<std::string> &folders() const = 0;

    using Take = std::function<bool(std::string_view name, std::string *content)>; // false: enough
    // A folder's direct files by name; false: unreadable
    virtual bool each(std::string_view folder, const Take &take) const = 0;

    using Piece = std::function<bool(const char *data, std::size_t size)>; // false: enough
    // One file in pieces, unpacked
    virtual bool read(std::string_view path, const Piece &take) const = 0;
};

} // namespace osc

#endif // OSC_FILES_H
