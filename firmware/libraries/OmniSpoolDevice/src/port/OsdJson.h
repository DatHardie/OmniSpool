#ifndef OSD_JSON_H
#define OSD_JSON_H

#include "../session/OsdReader.h"

#include <OscBambu.h>
#include <OscJson.h>

#include <string>

// JSON text to types of OmniSpoolCore, by cJSON
namespace osd::json {

// false: not an object; lists become Kind::Other
bool parseObject(const osc::Bytes &text, osc::JsonObject *object);
// Dump file of the app; else invalid
osc::bambu::Dump parseDump(const osc::Bytes &text);
// One line of the reader part
Incoming parseLine(const std::string &line);

} // namespace osd::json

#endif // OSD_JSON_H
