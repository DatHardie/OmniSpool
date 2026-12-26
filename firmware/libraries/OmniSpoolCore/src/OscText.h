#ifndef OSC_TEXT_H
#define OSC_TEXT_H

#include "OscFeatures.h"

#include <functional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace osc {

// User-visible text, translated only when shown
class Text
{
    // Character types are no numbers
    template <typename T>
    static constexpr bool isNumber()
    {
        return std::is_integral_v<T> && !std::is_same_v<T, bool> && !std::is_same_v<T, char>
               && !std::is_same_v<T, wchar_t> && !std::is_same_v<T, char16_t>
               && !std::is_same_v<T, char32_t>
#if defined(__cpp_char8_t)
               && !std::is_same_v<T, char8_t>
#endif
            ;
    }

public:
    Text() = default;
    // context and source must be string literals
    Text(const char *context, const char *source) : m_context(context), m_source(source) {}

    // Appends the next %1..%99 argument
    Text &arg(std::string value) &;
    Text &arg(const char *value) & { return arg(std::string(value)); }
    template <typename T, std::enable_if_t<isNumber<T>(), int> = 0>
    Text &arg(T value) &
    {
        return arg(std::to_string(value));
    }
    // Temporaries return a value, not a dangling reference
    Text arg(std::string value) && { return std::move(arg(std::move(value))); }
    Text arg(const char *value) && { return std::move(arg(value)); }
    template <typename T, std::enable_if_t<isNumber<T>(), int> = 0>
    Text arg(T value) &&
    {
        return std::move(arg(value));
    }
    // Nested text, translated together with this one
    Text &arg(const Text &value) &;
    Text arg(const Text &value) && { return std::move(arg(value)); }

    // Arguments replaced by texts; empty: kept
    Text withArgs(const std::function<Text(const std::string &)> &named) const;

    const char *context() const { return m_context; }
    const char *source() const { return m_source; }
    const std::vector<std::string> &args() const { return m_args; }
    bool isEmpty() const { return !m_source || !*m_source; }

    // What code has to recognize in a text
    // Stays: a reset does not change it
    enum class Meaning { None, PasswordUnknown, NotProtected, Stays, Written };
    Text as(Meaning meaning) &&
    {
        m_meaning = meaning;
        return std::move(*this);
    }
    Meaning meaning() const { return m_meaning; }

    // context, source -> translated UTF-8 template
    using Translator = std::function<std::string(const char *, const char *)>;
    std::string render(const Translator &translate) const;
    // Untranslated, for logs and tests
    std::string render() const;

private:
    std::vector<std::string> renderedArgs(const Translator &translate) const;

    const char *m_context = "";
    const char *m_source = "";
    Meaning m_meaning = Meaning::None;
    std::vector<std::string> m_args; // nested ones untranslated
    std::vector<size_t> m_nestedAt;  // their index in m_args
    std::vector<Text> m_nested;
};

// One pass, %1..%99 by number; unmatched markers stay
std::string substitute(const std::string &pattern, const std::vector<std::string> &args);
// All in one; pattern: literal with %1, %2
Text joined(const std::vector<Text> &texts, const char *pattern = "%1 %2");

} // namespace osc

// lupdate reads this as QT_TRANSLATE_NOOP(context, source)
#define OSC_TR(context, source) ::osc::Text(context, source)
// Text only a status line shows
#if OSC_FEATURE_STEP_TEXTS
#define OSC_STEP(context, source) ::osc::Text(context, source)
#else
#define OSC_STEP(context, source) ::osc::Text()
#endif

#endif // OSC_TEXT_H
