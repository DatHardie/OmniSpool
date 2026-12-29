#ifndef OSD_HTTP_H
#define OSD_HTTP_H

#include "../session/OsdSpoolman.h"

#include <functional>
#include <mutex>
#include <string>

namespace osd {

// Requests over Wi-Fi, in an own task
// Needs the Wi-Fi started before
Http httpClient();

// Held by every task making TLS connections
// Its computing leaves no time for others
std::mutex &handshake();

// Off during a request, else each packet waits
class NoPowerSave
{
public:
    NoPowerSave();
    ~NoPowerSave();
    NoPowerSave(const NoPowerSave &) = delete;
    NoPowerSave &operator=(const NoPowerSave &) = delete;

private:
    static void count(int more);
};
#if defined(OSD_SCRIPT)
unsigned httpStackLeft(); // 0: not started
#endif

} // namespace osd

#endif // OSD_HTTP_H
