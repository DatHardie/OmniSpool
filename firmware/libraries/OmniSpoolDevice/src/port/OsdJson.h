#ifndef OSD_JSON_H
#define OSD_JSON_H

#include "../session/OsdReader.h"

#include <OscBambu.h>
#include <OscJson.h>
#include <OscPasswordExport.h>
#include <OscSpoolman.h>

#include <string>
#include <vector>

// JSON text to types of OmniSpoolCore, by cJSON
namespace osd::json {

// false: not an object; lists become Kind::Other
bool parseObject(const osc::Bytes &text, osc::JsonObject *object);
// Dump file of the app; else invalid
osc::bambu::Dump parseDump(const osc::Bytes &text);
// One element of a list; false: not usable
bool parseSpool(const std::string &json, osc::spoolman::Spool *spool);
bool parseFilament(const std::string &json, osc::spoolman::Filament *filament);
bool parseCatalog(const std::string &json, osc::spoolman::Filament *filament); // of SpoolmanDB
// Answer to a scan: one owner or none
bool parseScan(const osc::Bytes &json, std::vector<osc::spoolman::Spool> *spools,
               std::vector<osc::spoolman::Filament> *filaments);
// Decrypted content of a password export
osc::pwexport::State parsePasswords(const osc::Bytes &json, osc::pwexport::Content *content);
// One line of the reader part
Incoming parseLine(const std::string &line);

} // namespace osd::json

#endif // OSD_JSON_H
