#ifndef OSC_STRINGS_H
#define OSC_STRINGS_H

#include <string>

// Text helpers that behave like their QString models
namespace osc {

// QString::trimmed: Unicode white space at both ends
std::string trimmed(const std::string &utf8);
// ASCII letters to upper case, other bytes unchanged
std::string upperAscii(std::string text);
// QString::toInt: up to NUL; blanks, sign, digits
int toInt(const std::string &text, bool *ok = nullptr);
// QString::toDouble(&ok) succeeds and is above 0
bool isPositiveNumber(const std::string &text);

} // namespace osc

#endif // OSC_STRINGS_H
