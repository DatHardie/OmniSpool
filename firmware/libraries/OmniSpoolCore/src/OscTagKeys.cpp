#include "OscTagKeys.h"

#include "OscMfc.h"
#include "OscStrings.h"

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

bool isFactoryPwd(const Bytes &password)
{
    return password.compare(0, 4, factoryPassword(), 0, 4) == 0;
}

#if OSC_FEATURE_PC_EXTRAS
bool typedPassword(const std::string &digits, Bytes *pwd, Bytes *pack)
{
    Bytes bytes;
    const bool hex = digits.find_first_not_of("0123456789ABCDEFabcdef") == std::string::npos;
    if (!hex || (digits.size() != 8 && digits.size() != 12) || !fromHex(digits, &bytes))
        return false;
    *pwd = bytes.substr(0, 4);
    *pack = bytes.size() == 6 ? bytes.substr(4) : Bytes(2, '\0');
    return true;
}

Text nameProblem(const std::string &name, const std::vector<std::string> &taken)
{
    const std::string wanted = trimmed(name);
    if (wanted.empty())
        return OSC_TR("NewPasswordDialog", "Enter a name.");
    if (std::find(taken.begin(), taken.end(), wanted) != taken.end())
        return OSC_TR("NewPasswordDialog", "This name is already used.");
    return {};
}

Text digitsProblem(const std::string &digits)
{
    Bytes pwd, pack;
    if (!typedPassword(digits, &pwd, &pack))
        return OSC_TR("NewPasswordDialog", "The password needs 12 hex digits; with 8 the last "
                                           "four count as 0000.");
    if (isFactoryPwd(pwd))
        return OSC_TR("NewPasswordDialog", "Tags come with the password FFFFFFFF; it protects "
                                           "nothing. Choose other digits.");
    return {};
}
#endif // OSC_FEATURE_PC_EXTRAS

Bytes drawPassword(const std::function<Bytes(std::size_t)> &random)
{
    Bytes drawn = random(6);
    while (isFactoryPwd(drawn))
        drawn = random(6);
    if (drawn.size() != 6)
        drawn.clear();
    return drawn;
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

#if OSC_FEATURE_TAG_REPORT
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
#endif // OSC_FEATURE_TAG_REPORT

} // namespace osc::tagkeys
