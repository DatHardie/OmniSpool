#ifndef FAKEUPDATE_H
#define FAKEUPDATE_H

#include <OsdUpdate.h>

#include <optional>
#include <string>
#include <vector>

// Releases page and flash memory of the tests
namespace fakeupdate {

inline constexpr const char *Board = "esp32s3_lcdwiki_es3c40p";

struct FakeUpdate
{
    std::vector<std::string> asked; // addresses
    std::uint32_t size = 0, loaded = 0;
    osc::Bytes sha256;
    int version = 0;
    std::optional<osd::UpdatePort::Reply> reply;
    bool tooLate = false;
    int abandoned = 0, restarts = 0;
    std::string genuine; // text the signature belongs to
    bool pcReads = false, ends = false; // ends: one given up
    int claims = 0; // held now

    osd::UpdatePort port()
    {
        osd::UpdatePort p;
        p.get = [this](const std::string &url) { asked.push_back(url); };
        p.install = [this](const std::string &url, std::uint32_t bytes, const osc::Bytes &hash, int number) {
            asked.push_back(url);
            size = bytes;
            sha256 = hash;
            version = number;
        };
        p.next = [this](osd::UpdatePort::Reply *r) {
            if (!reply)
                return false;
            *r = *reply;
            reply.reset();
            return true;
        };
        p.loaded = [this] { return loaded; };
        p.abandon = [this] {
            abandoned += !tooLate;
            return !tooLate;
        };
        p.isGenuine = [this](const osc::Bytes &signature, const osc::Bytes &text) {
            return signature == osc::Bytes(64, 'S') && text == genuine;
        };
        p.restart = [this] { ++restarts; };
        p.claim = [this] {
            claims += !pcReads;
            return !pcReads;
        };
        p.release = [this] { --claims; };
        p.busy = [this] { return ends; };
        p.room = 0x640000;
        return p;
    }
    static std::string text(int version, const std::string &size = "3040352", const std::string &board = Board,
                            const std::string &hash = std::string(64, 'a'), const std::string &format = "omnispool-update/1")
    {
        return "{\"format\":\"" + format + "\",\"board\":\"" + board + "\",\"fw\":" + std::to_string(version)
            + ",\"size\":" + size + ",\"sha256\":\"" + hash + "\"}";
    }
    // Base64 of 64 times 'S'
    static std::string signature()
    {
        std::string s;
        for (int i = 0; i < 21; ++i)
            s += "U1NT";
        return s + "Uw==";
    }
    void offers(const std::string &description)
    {
        genuine = description;
        reply = osd::UpdatePort::Reply{200, description + "\n" + signature() + "\n", {}, {}};
    }
};

} // namespace fakeupdate

#endif // FAKEUPDATE_H
