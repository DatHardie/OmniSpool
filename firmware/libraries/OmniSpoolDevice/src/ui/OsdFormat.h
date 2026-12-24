#ifndef OSD_FORMAT_H
#define OSD_FORMAT_H

#include <cstdint>
#include <string>

// Values as the screens show them
namespace osd::ui {

// Decimal comma in German
std::string decimal(std::string number);
// Joins the parts with a middle dot
void append(std::string *text, const std::string &part);
// "190–230 °C", empty if unknown
std::string temperatures(int minTemp, int maxTemp);
// Rounded up, one digit
std::string megabytes(std::uint32_t bytes);

} // namespace osd::ui

#endif // OSD_FORMAT_H
