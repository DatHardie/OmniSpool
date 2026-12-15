#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <OmniSpoolProtocol.h>

#include <QLatin1StringView>

// Protokollnamen als Qt-Zeichenkette (QT_NO_CAST_FROM_ASCII)
namespace proto {

inline QLatin1StringView str(const char *name)
{
    return QLatin1StringView(name);
}

// Answered by ReaderConnection, never sent to a reader
inline constexpr QLatin1StringView CmdBambuRead("bamburead");
inline constexpr QLatin1StringView CmdBambuKeys("bambukeys");
inline constexpr QLatin1StringView KeyBlocks("blocks"); // CmdBambuRead: 64 hex blocks

} // namespace proto

#endif // PROTOCOL_H
