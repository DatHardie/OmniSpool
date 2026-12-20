#include "OsdTexts.h"

#include <cstring>

namespace osd::texts {

namespace {

Language g_language = Language::English;

int compare(const Entry &e, const char *context, const char *source)
{
    const int c = std::strcmp(e.context, context);
    return c != 0 ? c : std::strcmp(e.source, source);
}

} // namespace

Language fromCode(const char *code)
{
    return code && std::strcmp(code, "de") == 0 ? Language::German : Language::English;
}

const char *code(Language language)
{
    return language == Language::German ? "de" : "en";
}

void setLanguage(Language language)
{
    g_language = language;
}

Language language()
{
    return g_language;
}

const char *translate(Language language, const char *context, const char *source)
{
    if (language != Language::German || !context || !source)
        return source;
    // Binary search; table sorted by the generator
    std::size_t low = 0, high = GermanCount;
    while (low < high) {
        const std::size_t mid = low + (high - low) / 2;
        const int c = compare(German[mid], context, source);
        if (c == 0)
            return German[mid].translation;
        if (c < 0)
            low = mid + 1;
        else
            high = mid;
    }
    return source;
}

std::string render(const osc::Text &text)
{
    return text.render([](const char *context, const char *source) {
        return std::string(translate(g_language, context, source));
    });
}

} // namespace osd::texts
