#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <OmniSpoolProtocol.h>
#include <OscSplitter.h>
#include <OscType5.h>

#include <QLatin1StringView>

// Protokollnamen als Qt-Zeichenkette (QT_NO_CAST_FROM_ASCII)
namespace proto {

inline QLatin1StringView str(const char *name)
{
    return QLatin1StringView(name);
}

// Answered by ReaderConnection, never sent to a reader
inline constexpr QLatin1StringView CmdBambuRead(osc::CmdBambuRead);
inline constexpr QLatin1StringView CmdBambuKeys("bambukeys");
inline constexpr QLatin1StringView KeyBlocks(osc::KeyBlocks); // CmdBambuRead: 64 hex blocks
// "select" reply of ReaderConnection for an NFC-V tag
inline constexpr QLatin1StringView TypeIso15693(osc::type5::SelectType);
inline constexpr QLatin1StringView KeySystemInfo(osc::type5::KeySystemInfo); // hex, as the tag sent it

} // namespace proto

#endif // PROTOCOL_H
