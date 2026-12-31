#ifndef OSC_STRINGS_H
#define OSC_STRINGS_H

#include <string>
#include <vector>

// Text helpers that behave like their QString models
namespace osc {

// QString::trimmed: Unicode white space at both ends
std::string trimmed(const std::string &utf8);
// Strict: no overlong forms, no surrogates
bool isUtf8(const std::string &bytes);
// ASCII letters to upper case, other bytes unchanged
std::string upperAscii(std::string text);
// ASCII letters only: UIDs, file names
bool equalNoCase(const std::string &a, const std::string &b);
// Lower case without accents, for searching
std::string fold(const std::string &utf8);
// Runs of A-Z and 0-9
std::vector<std::string> upperWords(const std::string &upper);
// QString::toInt: up to NUL; blanks, sign, digits
int toInt(const std::string &text, bool *ok = nullptr);
// QString::toLongLong, read like toInt
bool toLongLong(const std::string &text, long long *out);
// QString::toDouble without infinity and nan
bool toDouble(const std::string &text, double *out);
// Six digits, like QString::number
std::string numberText(double value);
// As in QJsonDocument: as many digits as needed
std::string exactNumberText(double value);
// One value of a URL query, UTF-8
std::string percentEncoded(const std::string &text);

} // namespace osc

#endif // OSC_STRINGS_H
