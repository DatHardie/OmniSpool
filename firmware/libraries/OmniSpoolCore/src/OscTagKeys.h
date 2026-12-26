#ifndef OSC_TAGKEYS_H
#define OSC_TAGKEYS_H

#include "OscBambu.h"
#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscHkdf.h"
#include "OscText.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

// Key candidates for a tag, by origin
namespace osc::tagkeys {

enum class Source { Transport, Mad, Ndef, Bambu, Dump, Zero, Password, Read };

struct Key
{
    Bytes key;
    Source source = Source::Transport;
    bool isEmpty() const { return key.empty(); }
};

struct Keys
{
    std::vector<std::vector<Key>> classicA; // per sector, in order
    std::vector<std::vector<Key>> classicB; // per sector, in order
    std::vector<Bytes> ntagPasswords;       // PWD + PACK, 6 bytes
};

// Defaults, Bambu keys, stored dump of uid
Keys forUid(const std::string &uid, int sectors, const bambu::Dump &dump, const HmacSha256 &hmac);
// OmniSpool password: MFC key B, NTAG PWD+PACK
void addPassword(Keys *keys, const Bytes &pwdPack);
// NTAG21x as delivered: PWD FFFFFFFF, PACK 0000
Bytes factoryPassword();
// PWD as delivered: protects nothing
bool isFactoryPwd(const Bytes &password); // PWD, or PWD + PACK
// Random PWD + PACK, never the factory PWD
Bytes drawPassword(const std::function<Bytes(std::size_t)> &random); // empty: no random bytes
#if OSC_FEATURE_PC_EXTRAS
// Typed PWD and PACK; 8 digits: PACK 0000
bool typedPassword(const std::string &digits, Bytes *pwd, Bytes *pack);
// Empty: a new password may get them
Text nameProblem(const std::string &name, const std::vector<std::string> &taken);
Text digitsProblem(const std::string &digits);
#endif
// Keys known from elsewhere, per sector
void addKeys(Keys *keys, const Keys &more);
#if OSC_FEATURE_TAG_REPORT
Text sourceName(Source source);
#endif

} // namespace osc::tagkeys

#endif // OSC_TAGKEYS_H
