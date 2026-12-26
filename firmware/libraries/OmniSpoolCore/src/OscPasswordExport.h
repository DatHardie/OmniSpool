#ifndef OSC_PASSWORDEXPORT_H
#define OSC_PASSWORDEXPORT_H

#include "OscBytes.h"
#include "OscJson.h"
#include "OscText.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Export file of tag passwords, app and device
// Argon2id, XChaCha20-Poly1305 (IETF); encryption stays with the caller
namespace osc::pwexport {

struct Cost
{
    int passes;
    std::uint32_t memory; // bytes
};
inline constexpr Cost Computer = {3, 256u << 20};
// Fits the display device; a minimum of OWASP's
// Password Storage Cheat Sheet: 7 MiB, 5 passes
inline constexpr Cost Device = {5, 7u << 20};
// Limits: a file must not block the reader
inline constexpr int MaxPasses = 10;
inline constexpr std::uint32_t MaxMemory = 1u << 30;

inline constexpr std::size_t KeyBytes = 32, SaltBytes = 16, NonceBytes = 24, TagBytes = 16;
inline constexpr const char *AssociatedData = "omnispool-ntag-passwords-encrypted/1";

struct File
{
    Cost cost = {0, 0};
    Bytes salt, nonce, cipher; // cipher ends with the tag
};
enum class State { Ok, Foreign, Damaged, TooMuchMemory };
State readFile(const JsonObject &json, std::uint32_t maxMemory, File *file);
std::string fileText(const File &file);
// Why a file is refused; Ok: empty
Text stateText(State state); // TooMuchMemory: as Damaged
// The key did not open the file
Text wrongPassphraseText();

struct Password
{
    std::string name;
    Bytes pwd, pack; // 4 and 2 bytes
};
using Links = std::vector<std::pair<std::string, std::string>>; // UID, name
struct Content
{
    std::vector<Password> passwords;
    Links linked;
    Links pending; // of stopped writes; older apps skip them
};
void wipe(Content *content);
// Reading: OscPasswordExportJson.h
std::string contentText(const Content &content);

// The device cannot type other characters or more
inline constexpr std::size_t MinPassphrase = 8, MinDevicePassphrase = 12, MaxDevicePassphrase = 128;
bool isDevicePassphrase(const std::string &text);
// Why it is none
Text devicePassphraseText();
inline constexpr std::size_t MaxDeviceName = 64; // bytes
// pwdsave: most lines, see PROTOCOL.md
inline constexpr int MaxTransferLines = 511;
bool isDeviceName(const std::string &name);
#if OSC_FEATURE_PC_EXTRAS
// Empty: isDeviceName(name)
Text deviceNameProblem(const std::string &name);
#endif
// "name (2)" if name is taken
// forDevice: cut to its space; needs isDeviceName(name)
std::string uniqueName(const std::string &name, const std::vector<std::string> &taken, bool forDevice = false);

// What an import adds; never replaces a password
struct Merge
{
    struct Added
    {
        std::size_t index; // in the imported list
        std::string name;
        bool renamed;
    };
    std::vector<Added> added;
    std::vector<std::string> known; // the list has them, too
    Links linked, pending;          // new ones, UID in upper case
};
// saved: entries without digits only take their name
Merge merge(const Content &saved, const Content &imported, bool forDevice = false);

std::string toBase64(const Bytes &bytes);
// Strict, with padding; false: *out unchanged
bool fromBase64(const std::string &text, Bytes *out);

} // namespace osc::pwexport

#endif // OSC_PASSWORDEXPORT_H
