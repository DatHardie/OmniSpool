#ifndef OSD_KDF_H
#define OSD_KDF_H

#include "../session/OsdPasswordFiles.h"

namespace osd {

// Of loop(), above slow work on its core
inline constexpr unsigned ReaderPriority = 2;

// Argon2id in an own task on core 1
Kdf backgroundKdf();

} // namespace osd

#endif // OSD_KDF_H
