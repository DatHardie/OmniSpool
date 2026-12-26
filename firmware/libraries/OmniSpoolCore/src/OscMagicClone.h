#ifndef OSC_MAGICCLONE_H
#define OSC_MAGICCLONE_H

#include "OscBytes.h"
#include "OscSequence.h"

#include <string>
#include <vector>

// Reader steps for magic card clones
namespace osc::magicclone {

inline constexpr int GtuTimeoutMs = 1000; // Proxmark3 MifareG4WriteBlk

// Gen 1 backdoor write, as Proxmark3 cload
std::vector<Step> ufuidWrite(const Bytes &blocks, int firstBlock = 0);
// Seal UFUID for good (RFID Tag Guide WriteTags.md)
std::vector<Step> ufuidSeal();
// Gen 2/FUID: block 0, then the rest
// rest: only these sectors, without block 0
std::vector<Step> cuidWrite(const Bytes &blocks, const std::string &targetUid, int maxLine,
                            const std::vector<bool> &rest = {});
// Gen 4 GTU write with password
std::vector<Step> gtuWrite(const Bytes &blocks, const Bytes &password = Bytes(4, '\0'), int firstBlock = 0);
// Same tag as checked: select, block 0, wupa
std::vector<Step> boundTo(const std::string &uid, std::vector<Step> steps, const std::string &newUid = {});
// The clone failed before its first write
// backdoor: its steps compare the UID before writing
bool nothingWritten(bool backdoor, int failedStep, const std::string &code);

} // namespace osc::magicclone

#endif // OSC_MAGICCLONE_H
