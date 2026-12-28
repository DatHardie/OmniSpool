#ifndef OSD_UNPACK_H
#define OSD_UNPACK_H

#include <cstddef>
#include <functional>

namespace osd {

using Pieces = std::function<bool(const char *, std::size_t)>;

// Takes packed pieces, gives take the content
// false: damaged or refused; callers check the content
Pieces gunzip(Pieces take); // RFC 1952
Pieces inflate(Pieces take); // zlib, RFC 1950

} // namespace osd

#endif // OSD_UNPACK_H
