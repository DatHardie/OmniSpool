#include "devicetigertag.h"

#include "devicetexts.h"

#include <OscTigerSource.h>

using namespace Qt::StringLiterals;

namespace devicetigertag {

QByteArray generate(const osc::Files &files, QString *error)
{
    error->clear();
    osc::tigerdb::Tables tables;
    if (!osc::tigerdb::readTables(files, &tables)) {
        *error = u"the TigerTag database is not readable"_s;
        return {};
    }
    QByteArray lines;
    for (const QByteArray &line : QByteArray::fromStdString(osc::tigerdb::tablesText(tables)).split('\n')) {
        if (!line.isEmpty())
            lines += "    " + devicetexts::literal(line + '\n') + '\n';
    }
    return "// Generated from database/ of the TigerTag-RFID-Guide by update_device_tigertag, do not edit\n"
           "// Data: TigerTag-RFID-Guide (https://github.com/TigerTag-Project/TigerTag-RFID-Guide), CC0-1.0\n"
           "#include \"OsdTigerTag.h\"\n\n"
           "namespace osd::tigertag {\n\n"
           "const char *shippedNames()\n{\n    return\n" + lines.chopped(1) + ";\n}\n\n"
           "} // namespace osd::tigertag\n";
}

} // namespace devicetigertag
