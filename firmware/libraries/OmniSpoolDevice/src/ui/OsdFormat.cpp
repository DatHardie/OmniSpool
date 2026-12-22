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

} // namespace osd::ui
