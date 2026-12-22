#ifndef OSD_HTTP_H
#define OSD_HTTP_H

#include "../session/OsdSpoolman.h"

#include <functional>
#include <string>

namespace osd {

// Requests over Wi-Fi, in an own task
// Needs the Wi-Fi started before
Http httpClient();

// One GET in the task of the caller, without login
struct Fetch
{
    std::string url;
    std::function<bool(const std::string &url)> mayFollow; // redirects
    std::function<bool()> stop;                            // the user gave up
    std::function<bool(const char *data, std::size_t size)> take; // body of a 200; false: enough
    int limitS = 30; // for all of it
};
osc::Text fetch(const Fetch &fetch, int *status); // empty: complete
#if defined(OSD_SCRIPT)
unsigned httpStackLeft(); // 0: not started
#endif

} // namespace osd

#endif // OSD_HTTP_H
