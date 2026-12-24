#include "OscStrings.h"

#include <algorithm>
#include <climits>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace osc {

namespace {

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

// Exact rounding midpoints as 0.digits * 10^E
// 2^1024 - 2^970, E 309: infinity from here
const char OverflowMidpoint[] =
    "1797693134862315807937289714053034150799341327100378269361737789804449682927"
    "6475094664901797758720709633028641669288791094655554785194040263065748867150"
    "5820681908902000708383676273854845817711531764475730270069855571366959622842"
    "9148198608349364752927190741684443655107043427115596995080930428801779041744"
    "97792";
// 2^-1075, E = -323: up to here zero
const char UnderflowMidpoint[] =
    "2470328229206232720882843964341106861825299013071623822127928412503377536351"
    "0437593264991818081799618989828234772285886546332835517796989819938739800539"
    "0939063150356595155702263922908583924491051844359318028499365361525003193704"
    "5767824921936562366986365848075700158576926990370631192827955855133292783433"
    "8409351978015531246597263579574622766465272827220056374006485499977096599470"
    "4540208281662262378573934507363390079677619305775067401763246736009689513405"
    "3553745851666113422376667860416215968046191446729184030053005753084904876539"
    "1711386591646239524912623653881879636239373280423891018672348497668235089863"
    "3885879256283027559956575244555072551893136908362547791869486679949683240497"
    "05821028513185451396213837722826145437693412532098591327667236328125";

bool isBlank(char c)
{
    return c == ' ' || (c >= 9 && c <= 13);
}

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

bool equalNoCase(const std::string &s, size_t at, const char *word)
{
    for (size_t k = 0; word[k]; ++k) {
        if (at + k >= s.size() || (s[at + k] | 0x20) != word[k])
            return false;
    }
    return true;
}

// Digit strings, the shorter padded with zeros
int compareDigits(const std::string &a, const char *b)
{
    const std::string bs(b);
    const size_t n = a.size() > bs.size() ? a.size() : bs.size();
    for (size_t i = 0; i < n; ++i) {
        const char x = i < a.size() ? a[i] : '0';
        const char y = i < bs.size() ? bs[i] : '0';
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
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

bool isPositiveNumber(const std::string &text)
{
    const std::string s = trimmed(text);
    size_t i = 0;
    bool negative = false;
    if (i < s.size() && (s[i] == '+' || s[i] == '-'))
        negative = s[i++] == '-';
    // inf and nan as QString::toDouble reads them
    if (s.size() - i == 3 && equalNoCase(s, i, "inf"))
        return !negative;
    if (s.size() == 3 && equalNoCase(s, 0, "nan"))
        return false;
    std::string digits; // significant, no leading zeros
    long long exponent = 0; // value = 0.digits * 10^exponent
    bool any = false, point = false;
    for (; i < s.size() && (isDigit(s[i]) || (s[i] == '.' && !point)); ++i) {
        if (s[i] == '.') {
            point = true;
            continue;
        }
        any = true;
        if (digits.empty() && s[i] == '0') {
            if (point)
                --exponent;
            continue;
        }
        digits += s[i];
        if (!point)
            ++exponent;
    }
    if (!any)
        return false;
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        bool minus = false;
        if (i < s.size() && (s[i] == '+' || s[i] == '-'))
            minus = s[i++] == '-';
        const size_t start = i;
        long long e = 0;
        for (; i < s.size() && isDigit(s[i]); ++i) {
            if (e < 1000000000)
                e = e * 10 + (s[i] - '0');
        }
        if (i == start)
            return false;
        exponent += minus ? -e : e;
    }
    if (i != s.size() || digits.empty() || negative)
        return false; // invalid, zero or negative
    // Round half to even: both midpoints fail
    if (exponent > 309 || (exponent == 309 && compareDigits(digits, OverflowMidpoint) >= 0))
        return false;
    if (exponent < -323 || (exponent == -323 && compareDigits(digits, UnderflowMidpoint) <= 0))
        return false;
    return true;
}

} // namespace osc
