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
// "215 of 1000 g"; left empty: "1000 g"
std::string weight(const std::string &full, const std::string &left);
// "#1A2B3C", with alpha only if transparent
std::string colorCode(const std::string &hex);
// Rounded up, one digit
std::string megabytes(std::uint32_t bytes);

} // namespace osd::ui

#endif // OSD_FORMAT_H
