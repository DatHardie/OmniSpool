#ifndef FAKEUPDATE_H
#define FAKEUPDATE_H

#include <OsdUpdate.h>

#include <optional>
#include <string>
#include <vector>

// Web server and flash memory of the tests
namespace fakeupdate {

inline constexpr const char *Board = "esp32s3_lcdwiki_es3c40p";

struct FakeUpdate
{
    std::vector<std::string> asked; // addresses
    std::uint32_t loaded = 0, all = 0;
    osc::release::Offer taken; // by install()
    std::optional<osd::UpdatePort::Reply> reply;
    bool tooLate = false;
    int abandoned = 0, restarts = 0;
    bool pcReads = false, ends = false; // ends: one given up
    int claims = 0; // held now

    osd::UpdatePort port()
    {
        osd::UpdatePort p;
        p.look = [this](const std::string &address) {
            asked.push_back(address);
            reply.reset();
        };
        p.install = [this](const std::string &address, const osc::release::Offer &offer) {
            asked.push_back(address);
            taken = offer;
            reply.reset();
        };
        p.next = [this](osd::UpdatePort::Reply *r) {
            if (!reply)
                return false;
            *r = *reply;
            reply.reset();
            return true;
        };
        p.loaded = [this](std::uint32_t *bytes) {
            *bytes = all;
            return loaded;
        };
        p.abandon = [this] {
            if (tooLate)
                return false;
            ++abandoned;
            reply.reset();
            return true;
        };
        p.restart = [this] { ++restarts; };
        p.claim = [this] {
            claims += !pcReads;
            return !pcReads;
        };
        p.release = [this] { --claims; };
        p.busy = [this] { return ends; };
        return p;
    }
    void offers(int version, std::uint32_t size = 3040352)
    {
        reply = osd::UpdatePort::Reply{200, {version, size, osc::Bytes(32, '\xAA')}, {}, {}};
    }
};

} // namespace fakeupdate

#endif // FAKEUPDATE_H
