#include "OscStrings.h"

#include <algorithm>
#include <climits>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace osc {

namespace {

// U+00C0 to U+00FF; 0: not a letter
constexpr char Latin1[] = "aaaaaa\1ceeeeiiiidnooooo\0ouuuuy\1\1"
                          "aaaaaa\1ceeeeiiiidnooooo\0ouuuuy\1y";

// QChar::isSpace, measured with Qt 6.12
bool isSpace(char32_t c)
{
    return (c >= 9 && c <= 13) || c == 0x20 || c == 0x85 || c == 0xA0 || c == 0x1680
        || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F
        || c == 0x3000;
}

// Code point at i; invalid: *len 0
char32_t decode(const std::string &s, size_t i, size_t *len)
{
    const auto b = [&s](size_t k) { return static_cast<unsigned char>(s[k]); };
    const unsigned char c = b(i);
    size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    if (n == 0 || i + n > s.size()) {
        *len = 0;
        return 0;
    }
    char32_t cp = n == 1 ? c : c & (0x7F >> n);
    for (size_t k = 1; k < n; ++k) {
        if ((b(i + k) & 0xC0) != 0x80) {
            *len = 0;
            return 0;
        }
        cp = (cp << 6) | (b(i + k) & 0x3F);
    }
    *len = n;
    return cp;
}

bool isBlank(char c)
{
    return c == ' ' || (c >= 9 && c <= 13);
}

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

} // namespace

std::string trimmed(const std::string &s)
{
    size_t begin = 0;
    while (begin < s.size()) {
        size_t len = 0;
        const char32_t c = decode(s, begin, &len);
        if (len == 0 || !isSpace(c))
            break;
        begin += len;
    }
    size_t end = s.size();
    while (end > begin) {
        size_t start = end - 1;
        while (start > begin && (static_cast<unsigned char>(s[start]) & 0xC0) == 0x80)
            --start;
        size_t len = 0;
        const char32_t c = decode(s, start, &len);
        if (len == 0 || start + len != end || !isSpace(c))
            break;
        end = start;
    }
    return s.substr(begin, end - begin);
}

bool equalNoCase(const std::string &a, const std::string &b)
{
    const auto fold = [](char c) { return c >= 'A' && c <= 'Z' ? c + 32 : +c; };
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [fold](char x, char y) { return fold(x) == fold(y); });
}

std::string fold(const std::string &utf8)
{
    std::string out;
    out.reserve(utf8.size());
    for (size_t i = 0; i < utf8.size(); ++i) {
        const auto c = static_cast<unsigned char>(utf8[i]);
        const auto next = static_cast<unsigned char>(i + 1 < utf8.size() ? utf8[i + 1] : 0);
        if (c >= 'A' && c <= 'Z') {
            out += static_cast<char>(c + 0x20);
        } else if (c == 0xC3 && next >= 0x80 && next <= 0xBF) {
            const char letter = Latin1[next - 0x80];
            if (letter > 1)
                out += letter;
            else if (next == 0x86 || next == 0xA6)
                out += "ae";
            else if (next == 0x9E || next == 0xBE)
                out += "th";
            else if (next == 0x9F)
                out += "ss";
            else
                out.append(utf8, i, 2);
            ++i;
        } else {
            out += static_cast<char>(c);
        }
    }
    return out;
}

std::string upperAscii(std::string text)
{
    for (char &c : text) {
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 32);
    }
    return text;
}

std::vector<std::string> upperWords(const std::string &upper)
{
    std::vector<std::string> out;
    std::string w;
    for (const char c : upper) {
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            w += c;
        } else if (!w.empty()) {
            out.push_back(w);
            w.clear();
        }
    }
    if (!w.empty())
        out.push_back(w);
    return out;
}

int toInt(const std::string &text, bool *ok)
{
    long long value = 0;
    const bool valid = toLongLong(text, &value) && value >= INT_MIN && value <= INT_MAX;
    if (ok)
        *ok = valid;
    return valid ? static_cast<int>(value) : 0;
}

bool toLongLong(const std::string &text, long long *out)
{
    const std::string s = text.substr(0, text.find('\0')); // Qt stops at NUL
    size_t i = 0;
    while (i < s.size() && isBlank(s[i]))
        ++i;
    bool negative = false;
    if (i < s.size() && (s[i] == '+' || s[i] == '-'))
        negative = s[i++] == '-';
    const size_t digits = i;
    long long value = 0; // negative: LLONG_MIN has no positive twin
    while (i < s.size() && isDigit(s[i])) {
        const int digit = s[i++] - '0';
        if (value < (LLONG_MIN + digit) / 10)
            return false;
        value = value * 10 - digit;
    }
    if (i == digits)
        return false;
    while (i < s.size() && isBlank(s[i]))
        ++i;
    if (i != s.size() || (!negative && value == LLONG_MIN))
        return false;
    *out = negative ? value : -value;
    return true;
}

bool isUtf8(const std::string &s)
{
    static const char32_t least[] = {0, 0, 0x80, 0x800, 0x10000}; // by length
    for (size_t i = 0; i < s.size();) {
        if (!(s[i] & 0x80)) { // most, and long lists
            ++i;
            continue;
        }
        size_t len = 0;
        const char32_t c = decode(s, i, &len);
        if (len == 0 || c < least[len] || (c >= 0xD800 && c <= 0xDFFF) || c > 0x10FFFF)
            return false;
        i += len;
    }
    return true;
}

bool toDouble(const std::string &text, double *out)
{
    std::string s = trimmed(text);
    // Digits, point, exponent; no "0x" or "inf"
    size_t i = 0;
    const auto digits = [&s, &i] {
        const size_t start = i;
        while (i < s.size() && isDigit(s[i]))
            ++i;
        return i - start;
    };
    if (i < s.size() && (s[i] == '+' || s[i] == '-'))
        ++i;
    size_t count = digits();
    size_t point = std::string::npos;
    if (i < s.size() && s[i] == '.') {
        point = i++;
        count += digits();
    }
    if (count == 0)
        return false;
    const bool zero = s.find_first_of("123456789") >= i;
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < s.size() && (s[i] == '+' || s[i] == '-'))
            ++i;
        if (digits() == 0)
            return false;
    }
    if (i != s.size())
        return false;
    // strtod reads the point of the locale
    if (point != std::string::npos)
        s.replace(point, 1, std::localeconv()->decimal_point);
    const double value = std::strtod(s.c_str(), nullptr);
    if (!std::isfinite(value) || (value == 0 && !zero))
        return false; // too large or too small
    *out = value;
    return true;
}

namespace {

// printf text without the point of the locale
std::string printed(const char *format, int precision, double value)
{
    char text[40];
    const int size = std::snprintf(text, sizeof text, format, precision, value);
    std::string out(text, static_cast<size_t>(size));
    const std::string point = std::localeconv()->decimal_point;
    if (const size_t at = out.find(point); at != std::string::npos)
        out.replace(at, point.size(), ".");
    return out;
}

} // namespace

std::string numberText(double value)
{
    return printed("%.*g", 6, value + 0.0); // no "-0"
}

std::string exactNumberText(double value)
{
    // Whole numbers up to 2^53 without exponent
    if (value == std::floor(value) && std::fabs(value) <= 9007199254740992.0)
        return std::to_string(static_cast<long long>(value));
    std::string text;
    for (int digits = 0; digits < 17; ++digits) {
        text = printed("%.*e", digits, value);
        double back = 0;
        if (toDouble(text, &back) && back == value)
            break;
    }
    // d.ddde+XX: the shorter form wins
    const std::string sign = text[0] == '-' ? "-" : "";
    text.erase(0, sign.size());
    const size_t e = text.find('e');
    std::string digits = text.substr(0, e);
    if (digits.size() > 1)
        digits.erase(1, 1);
    const int count = static_cast<int>(digits.size());
    const int whole = std::atoi(text.c_str() + e + 1) + 1; // digits before the point
    if (whole <= 0 ? 1 - whole <= (count == 1 ? 3 : 4) : whole > count + 5)
        return sign + (whole <= 0 ? "0." + std::string(static_cast<size_t>(-whole), '0') + digits : text);
    if (whole <= 0)
        return sign + text;
    if (whole < count)
        return sign + digits.insert(static_cast<size_t>(whole), 1, '.');
    return sign + digits + std::string(static_cast<size_t>(whole - count), '0');
}

std::string percentEncoded(const std::string &text)
{
    static constexpr char Hex[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : text) {
        // Unreserved ones, RFC 3986 section 2.3
        if (isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '.' || c == '_'
            || c == '~') {
            out += c;
            continue;
        }
        const auto byte = static_cast<unsigned char>(c);
        out += {'%', Hex[byte >> 4], Hex[byte & 0x0F]};
    }
    return out;
}

} // namespace osc
