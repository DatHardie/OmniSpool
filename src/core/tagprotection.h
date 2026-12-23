#ifndef TAGPROTECTION_H
#define TAGPROTECTION_H

#include <OscTagProtection.h>

#include <QString>

#include <optional>

// Write protection of a tag
using TagProtection = osc::TagProtection;

// Names of --protect and "protection"
inline QString protectionName(TagProtection protection)
{
    switch (protection) {
    case TagProtection::Keep:
        return QStringLiteral("keep");
    case TagProtection::None:
        return QStringLiteral("none");
    case TagProtection::Password:
        return QStringLiteral("password");
    case TagProtection::Lock:
        return QStringLiteral("lock");
    }
    return {};
}

inline std::optional<TagProtection> protectionFromName(const QString &name)
{
    for (const TagProtection p : {TagProtection::Keep, TagProtection::None, TagProtection::Password,
                                  TagProtection::Lock}) {
        if (protectionName(p) == name)
            return p;
    }
    return std::nullopt;
}

#endif // TAGPROTECTION_H
