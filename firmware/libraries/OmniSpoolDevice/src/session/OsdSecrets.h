#ifndef OSD_SECRETS_H
#define OSD_SECRETS_H

#include "OsdDumps.h"

#include <OmniSpoolCore.h>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace osd {

// Encrypted records in flash, key on microSD card
class Secrets
{
public:
    enum class State {
        Ok,
        NoCard,
        NoFileSystem,
        NoKey,       // the card has no key file
        OtherKey,    // key of another device
        BadKey,      // key file damaged
        KeyNotRead,  // the card failed, perhaps just now
        Newer,       // written by a newer firmware
        Damaged,     // the record
        KeyNotSaved,
        NotStored,
        NotReadable, // the flash
        Full,        // too long for a record
        NoRandom,    // no true random numbers
    };
    using Fields = std::vector<std::pair<std::uint8_t, std::string>>;
    // By the port; empty result: failed
    struct Hooks
    {
        osc::HmacSha256 hmac;
        // XChaCha20-Poly1305 (IETF)
        std::function<osc::Bytes(const osc::Bytes &key, const osc::Bytes &nonce, const osc::Bytes &ad,
                                 const osc::Bytes &plain)> seal;
        std::function<bool(const osc::Bytes &key, const osc::Bytes &nonce, const osc::Bytes &ad,
                           const osc::Bytes &sealed, osc::Bytes *plain)> open;
        std::function<osc::Bytes(std::size_t)> random; // empty: no true random numbers now
        std::function<Storage::Read(const char *name, osc::Bytes *record)> load;
        std::function<bool(const char *name, const osc::Bytes &record)> store; // wipes the old one
        std::function<bool(const char *name)> erase;
    };
    static constexpr const char *KeyPath = "/OmniSpool/device-key.txt";

    Secrets(Storage card, Hooks hooks);

    Storage::State card() const { return m_card.state(); }
    // Both work without the card
    bool has(const char *name) const;
    bool erase(const char *name) const;
    State read(const char *name, Fields *fields) const;
    State key() const; // of the card
    // createKey false: NoKey if the card has none
    State write(const char *name, const Fields &fields, bool createKey) const;
    osc::Bytes random(std::size_t count) const { return m_hooks.random(count); } // empty: none now
    // Empty for Ok
    static osc::Text text(State state);
    // Newer, where nothing is saved then
    static osc::Text notSavedNewer();

private:
    struct Key;
    State loadKey(Key *key) const;
    State open(const char *name, const osc::Bytes &record, const Key &key, Fields *fields) const;
    State makeKey(Key *key) const;
    osc::Bytes idOf(const osc::Bytes &key) const;

    Storage m_card;
    Hooks m_hooks;
};

// Overwritten before it is freed
struct Secret
{
    Secret() = default;
    explicit Secret(osc::Bytes b) : bytes(std::move(b)) {}
    Secret(const Secret &) = delete;
    Secret &operator=(const Secret &) = delete;
    ~Secret() { osc::wipe(&bytes); }
    osc::Bytes bytes;
};
void wipe(Secrets::Fields *fields);

// The key stays: it opens what is saved
// held: for the next try
bool formatCard(const Storage &card, Secret *held);

} // namespace osd

#endif // OSD_SECRETS_H
