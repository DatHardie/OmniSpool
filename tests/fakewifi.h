#ifndef FAKEWIFI_H
#define FAKEWIFI_H

#include "core/corebridge.h"

#include <OmniSpoolCore.h>

#include <OsdWifi.h>

#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

#ifdef OMNISPOOL_HAVE_SODIUM
#include <sodium.h>
#endif

namespace fakewifi {

using osc::Bytes;

// Stand-in for XChaCha20-Poly1305, built from HMAC
inline Bytes mask(const Bytes &key, const Bytes &nonce, Bytes data)
{
    Bytes stream;
    for (int i = 0; stream.size() < data.size(); ++i)
        stream += corebridge::hmacSha256(key, nonce + char(i));
    for (std::size_t i = 0; i < data.size(); ++i)
        data[i] = char(data[i] ^ stream[i]);
    return data;
}

inline Bytes tagOf(const Bytes &key, const Bytes &nonce, const Bytes &ad, const Bytes &masked)
{
    return corebridge::hmacSha256(key, nonce + std::to_string(ad.size()) + ad + masked).substr(0, 16);
}

// Flash, cipher and random numbers of the device
class FakeVault
{
public:
    osd::Secrets::Hooks hooks()
    {
        osd::Secrets::Hooks h;
        h.hmac = corebridge::hmacSha256;
        h.seal = [](const Bytes &key, const Bytes &nonce, const Bytes &ad, const Bytes &plain) {
            const Bytes masked = mask(key, nonce, plain);
            return masked + tagOf(key, nonce, ad, masked);
        };
        h.open = [](const Bytes &key, const Bytes &nonce, const Bytes &ad, const Bytes &sealed, Bytes *plain) {
            if (sealed.size() < 16)
                return false;
            const Bytes masked = sealed.substr(0, sealed.size() - 16);
            if (tagOf(key, nonce, ad, masked) != sealed.substr(sealed.size() - 16))
                return false;
            *plain = mask(key, nonce, masked);
            return true;
        };
        h.random = [this](std::size_t count) {
            if (!radio)
                return Bytes();
            Bytes bytes;
            for (std::size_t i = 0; i < count; ++i)
                bytes += char(corebridge::hmacSha256("random", std::to_string(++drawn))[0]);
            return bytes;
        };
        h.load = [this](const char *name, Bytes *record) {
            ++loads;
            if (loadFails)
                return osd::Storage::Read::Failed;
            const auto it = records.find(name);
            if (it == records.end())
                return osd::Storage::Read::Missing;
            *record = it->second;
            return osd::Storage::Read::Ok;
        };
        h.store = [this](const char *name, const Bytes &record) {
            if (full)
                return false;
            records[name] = record;
            if (stored)
                stored();
            return true;
        };
        h.erase = [this](const char *name) { return !eraseFails && records.erase(name) == 1; };
        return h;
    }
#ifdef OMNISPOOL_HAVE_SODIUM
    // As OsdVault.cpp
    osd::Secrets::Hooks sodiumHooks()
    {
        osd::Secrets::Hooks h = hooks();
        h.seal = [](const Bytes &key, const Bytes &nonce, const Bytes &ad, const Bytes &plain) {
            if (key.size() != crypto_aead_xchacha20poly1305_ietf_KEYBYTES
                || nonce.size() != crypto_aead_xchacha20poly1305_ietf_NPUBBYTES)
                return Bytes();
            Bytes sealed(plain.size() + crypto_aead_xchacha20poly1305_ietf_ABYTES, '\0');
            unsigned long long size = 0;
            crypto_aead_xchacha20poly1305_ietf_encrypt(raw(sealed), &size, raw(plain), plain.size(), raw(ad),
                                                       ad.size(), nullptr, raw(nonce), raw(key));
            return sealed;
        };
        h.open = [](const Bytes &key, const Bytes &nonce, const Bytes &ad, const Bytes &sealed, Bytes *plain) {
            if (key.size() != crypto_aead_xchacha20poly1305_ietf_KEYBYTES
                || nonce.size() != crypto_aead_xchacha20poly1305_ietf_NPUBBYTES
                || sealed.size() < crypto_aead_xchacha20poly1305_ietf_ABYTES)
                return false;
            plain->resize(sealed.size());
            unsigned long long size = 0;
            const bool good = crypto_aead_xchacha20poly1305_ietf_decrypt(
                                  raw(*plain), &size, nullptr, raw(sealed), sealed.size(), raw(ad), ad.size(),
                                  raw(nonce), raw(key)) == 0;
            plain->resize(good ? size : 0);
            return good;
        };
        return h;
    }
    static unsigned char *raw(Bytes &b) { return reinterpret_cast<unsigned char *>(b.data()); }
    static const unsigned char *raw(const Bytes &b) { return reinterpret_cast<const unsigned char *>(b.data()); }
#endif

    std::map<std::string, Bytes> records;
    bool radio = true; // else no true random numbers
    bool full = false, loadFails = false, eraseFails = false;
    int loads = 0, drawn = 0;
    std::function<void()> stored; // called after storing
};

// Access points and driver; the test sends events
class FakeRadio
{
public:
    using Event = osd::Radio::Event;
    using Kind = Event::Kind;

    osd::Radio radio()
    {
        osd::Radio r;
        r.start = [this] { log.push_back("start"); return starts; };
        r.search = [this] { log.push_back("search"); return searches; };
        r.found = [this] { return networks; };
        r.join = [this](const std::string &ssid, const std::string &password) {
            log.push_back("join " + ssid);
            lastPassword = password;
            if (ssid.size() > 32 || password.size() > 63) // as OsdRadio.cpp
                return false;
            return badJoins > 0 ? --badJoins < 0 : joins;
        };
        r.rejoin = [this] { log.push_back("rejoin"); return joins; };
        r.leave = [this] {
            log.push_back("leave");
            if (answersLeave)
                lost(8);
        };
        r.next = [this](Event *event) {
            if (events.empty())
                return false;
            *event = events.front();
            events.pop_front();
            return true;
        };
        return r;
    }

    void lost(int reason) { events.push_back({Kind::Lost, reason, {}}); }
    void address(const std::string &ip = "192.0.2.7")
    {
        events.push_back({Kind::Joined, 0, {}});
        events.push_back({Kind::Address, 0, ip});
    }
    void done(bool good = true) { events.push_back({good ? Kind::Found : Kind::SearchFailed, 0, {}}); }
    // Calls since the last look
    std::string calls()
    {
        std::string text;
        for (const std::string &call : log)
            text += (text.empty() ? "" : ", ") + call;
        log.clear();
        return text;
    }

    std::vector<osd::Network> networks;
    std::deque<Event> events;
    std::vector<std::string> log;
    std::string lastPassword;
    int badJoins = 0; // the next ones fail
    bool starts = true, searches = true, joins = true, answersLeave = true;
};

} // namespace fakewifi

#endif // FAKEWIFI_H
