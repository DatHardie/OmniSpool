#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <OmniSpoolProtocol.h>

#include <QLatin1StringView>

// Protocol names as Qt strings (QT_NO_CAST_FROM_ASCII)
namespace proto {

inline QLatin1StringView str(const char *name)
{
    return QLatin1StringView(name);
}

} // namespace proto

#endif // PROTOCOL_H
