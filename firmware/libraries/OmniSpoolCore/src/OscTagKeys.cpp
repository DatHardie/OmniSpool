#include "OscTagKeys.h"

#include "OscMfc.h"

#include <algorithm>

namespace osc::tagkeys {

namespace {

void append(std::vector<Key> *list, const Bytes &key, Source source)
{
    if (key.size() != 6)
        return;
    for (const Key &k : *list) {
        if (k.key == key)
            return;
    }
    list->push_back({key, source});
}

bool equalNoCase(const std::string &a, const std::string &b)
{
    const auto fold = [](unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; };
    return a.size() == b.size()
        && std::equal(a.begin(), a.end(), b.begin(),
                      [&fold](unsigned char x, unsigned char y) { return fold(x) == fold(y); });
}

// QByteArray::mid; empty past the end
Bytes slice(const Bytes &b, size_t pos, size_t len)
{
    return pos > b.size() ? Bytes() : b.substr(pos, len);
}

} // namespace

Keys forUid(const std::string &uid, int sectors, const bambu::Dump &dump, const HmacSha256 &hmac)
{
    Keys keys;
    const Bytes zero(6, '\0');
    // Bambu Lab tags are 1K
    Bytes uidBytes;
    std::vector<Bytes> bambuKeys, bambuKeysB;
    // One final \n, as tagid accepts it
    const std::string hex = !uid.empty() && uid.back() == '\n' ? uid.substr(0, uid.size() - 1) : uid;
    if (sectors == 16 && fromHex(hex, &uidBytes)) {
        bambuKeys = bambu::Dump::deriveKeysA(uidBytes, hmac);
        bambuKeysB = bambu::Dump::deriveKeysB(uidBytes, hmac);
    }
    const bool useDump = dump.isValid() && sectors == 16 && equalNoCase(dump.uid, uid);
    for (int s = 0; s < sectors; ++s) {
        std::vector<Key> a;
        std::vector<Key> b;
        append(&a, mfc::transportKey(), Source::Transport);
        append(&a, mfc::madKeyA(), Source::Mad);
        append(&a, mfc::ndefKeyA(), Source::Ndef);
        if (bambuKeys.size() == 16)
            append(&a, bambuKeys[size_t(s)], Source::Bambu);
        append(&b, mfc::transportKey(), Source::Transport);
        if (useDump) {
            const Bytes t = slice(dump.data, size_t(s * 4 + 3) * bambu::Dump::BlockSize, bambu::Dump::BlockSize);
            if (slice(t, 0, 6) != zero)
                append(&a, slice(t, 0, 6), Source::Dump);
            if (slice(t, 10, 6) != zero)
                append(&b, slice(t, 10, 6), Source::Dump);
        }
        if (bambuKeysB.size() == 16)
            append(&b, bambuKeysB[size_t(s)], Source::Bambu);
        append(&a, zero, Source::Zero);
        append(&b, zero, Source::Zero); // older clones of own scans
        keys.classicA.push_back(a);
        keys.classicB.push_back(b);
    }
    return keys;
}

void addPassword(Keys *keys, const Bytes &pwdPack)
{
    if (pwdPack.size() != 6)
        return;
    for (std::vector<Key> &b : keys->classicB)
        append(&b, pwdPack, Source::Password);
    if (std::find(keys->ntagPasswords.begin(), keys->ntagPasswords.end(), pwdPack) == keys->ntagPasswords.end())
        keys->ntagPasswords.push_back(pwdPack);
}

Bytes factoryPassword()
{
    return Bytes(4, '\xFF') + Bytes(2, '\0');
}

void addKeys(Keys *keys, const Keys &more)
{
    for (size_t s = 0; s < std::min(keys->classicA.size(), more.classicA.size()); ++s) {
        for (const Key &k : more.classicA[s])
            append(&keys->classicA[s], k.key, k.source);
    }
    for (size_t s = 0; s < std::min(keys->classicB.size(), more.classicB.size()); ++s) {
        for (const Key &k : more.classicB[s])
            append(&keys->classicB[s], k.key, k.source);
    }
}

Text sourceName(Source source)
{
    switch (source) {
    case Source::Transport:
        return OSC_TR("tagkeys", "transport");
    case Source::Mad:
        return OSC_TR("tagkeys", "MAD");
    case Source::Ndef:
        return OSC_TR("tagkeys", "NDEF");
    case Source::Bambu:
        return OSC_TR("tagkeys", "Bambu");
    case Source::Dump:
        return OSC_TR("tagkeys", "dump");
    case Source::Zero:
        return OSC_TR("tagkeys", "zero");
    case Source::Password:
        return OSC_TR("tagkeys", "password");
    case Source::Read:
        return OSC_TR("tagkeys", "readable");
    }
    return {};
}

} // namespace osc::tagkeys
