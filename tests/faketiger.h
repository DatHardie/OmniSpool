#ifndef FAKETIGER_H
#define FAKETIGER_H

#include <OsdTiger.h>

#include <optional>
#include <string>
#include <utility>

// Download of the TigerTag products of the tests
namespace faketiger {

struct FakePort
{
    std::optional<osd::TigerReply> reply;
    int starts = 0, abandoned = 0;
    std::size_t loaded = 0, all = 0;
    std::string date; // of the index it got
    bool ends = false;

    osd::TigerPort port()
    {
        osd::TigerPort p;
        p.start = [this](const osc::tigerdb::Tables &current) {
            ++starts;
            reply.reset();
            date = current.date;
        };
        p.next = [this](osd::TigerReply *r) {
            if (!reply)
                return false;
            *r = *std::exchange(reply, {});
            return true;
        };
        p.loaded = [this](std::size_t *of) {
            *of = all;
            return loaded;
        };
        p.abandon = [this] {
            ++abandoned;
            reply.reset();
        };
        p.busy = [this] { return ends; };
        return p;
    }
};

} // namespace faketiger

#endif // FAKETIGER_H
