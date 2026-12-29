#ifndef OSD_UNPACK_H
#define OSD_UNPACK_H

#include <OmniSpoolCore.h>

#include <memory>

namespace osd {

std::unique_ptr<osc::Unpacker> newUnpacker(); // by the ROM's decoder

} // namespace osd

#endif // OSD_UNPACK_H
