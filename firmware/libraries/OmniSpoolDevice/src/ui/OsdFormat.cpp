#include "OsdFormat.h"

#include "../i18n/OsdTexts.h"

namespace osd::ui {

std::string decimal(std::string number)
{
    const size_t dot = number.find('.');
    if (dot != std::string::npos && texts::language() == texts::Language::German)
        number[dot] = ',';
    return number;
}

void append(std::string *text, const std::string &part)
{
    if (!part.empty())
        *text += (text->empty() ? "" : " · ") + part;
}

std::string temperatures(int minTemp, int maxTemp)
{
    if (maxTemp <= 0)
        return minTemp > 0 ? std::to_string(minTemp) + " °C" : std::string();
    if (minTemp <= 0 || minTemp == maxTemp)
        return std::to_string(maxTemp) + " °C";
    return std::to_string(minTemp) + "–" + std::to_string(maxTemp) + " °C";
}

std::string weight(const std::string &full, const std::string &left)
{
    if (full.empty())
        return {};
    //: %1 = grams left, %2 = grams of the full spool
    return left.empty() ? decimal(full) + " g" : texts::render(OSC_TR("OsdUi", "%1 of %2 g").arg(left).arg(decimal(full)));
}

std::string colorCode(const std::string &hex)
{
    const bool opaque = hex.size() == 8 && hex.compare(6, 2, "FF") == 0;
    return hex.empty() ? std::string() : "#" + (opaque ? hex.substr(0, 6) : hex);
}

std::string megabytes(std::uint32_t bytes)
{
    const std::uint32_t tenths = (bytes + 99999) / 100000;
    return decimal(std::to_string(tenths / 10) + "." + std::to_string(tenths % 10));
}

} // namespace osd::ui
