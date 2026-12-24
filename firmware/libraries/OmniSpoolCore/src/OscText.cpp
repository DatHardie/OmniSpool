#include "OscText.h"

namespace osc {

Text &Text::arg(std::string value) &
{
    m_args.push_back(std::move(value));
    return *this;
}

Text &Text::arg(const Text &value) &
{
    Text nested = value; // first: value may be *this
    m_args.push_back(nested.render());
    m_nestedAt.push_back(m_args.size() - 1);
    m_nested.push_back(std::move(nested));
    return *this;
}

std::vector<std::string> Text::renderedArgs(const Translator &translate) const
{
    std::vector<std::string> args = m_args;
    for (size_t i = 0; i < m_nested.size(); ++i)
        args[m_nestedAt[i]] = m_nested[i].render(translate);
    return args;
}

std::string Text::render(const Translator &translate) const
{
    if (isEmpty())
        return std::string();
    return substitute(translate ? translate(m_context, m_source) : std::string(m_source),
                      m_nested.empty() ? m_args : renderedArgs(translate));
}

std::string Text::render() const
{
    return render(Translator());
}

std::string substitute(const std::string &pattern, const std::vector<std::string> &args)
{
    std::string out;
    out.reserve(pattern.size());
    size_t i = 0;
    while (i < pattern.size()) {
        const char c = pattern[i];
        if (c != '%' || i + 1 >= pattern.size() || pattern[i + 1] < '1' || pattern[i + 1] > '9') {
            out += c;
            ++i;
            continue;
        }
        // One or two digits, as QString::arg reads them
        size_t len = 1;
        int n = pattern[i + 1] - '0';
        if (i + 2 < pattern.size() && pattern[i + 2] >= '0' && pattern[i + 2] <= '9') {
            n = n * 10 + (pattern[i + 2] - '0');
            len = 2;
        }
        if (n >= 1 && static_cast<size_t>(n) <= args.size())
            out += args[static_cast<size_t>(n) - 1];
        else
            out.append(pattern, i, len + 1);
        i += len + 1;
    }
    return out;
}

Text Text::withArgs(const std::function<Text(const std::string &)> &named) const
{
    Text out(m_context, m_source);
    out.m_meaning = m_meaning;
    size_t nested = 0;
    for (size_t i = 0; i < m_args.size(); ++i) {
        if (nested < m_nestedAt.size() && m_nestedAt[nested] == i) {
            out.arg(m_nested[nested++].withArgs(named));
            continue;
        }
        const Text name = named(m_args[i]);
        if (name.isEmpty())
            out.arg(m_args[i]);
        else
            out.arg(name);
    }
    return out;
}

Text joined(const std::vector<Text> &texts, const char *pattern)
{
    Text out;
    for (const Text &t : texts)
        out = out.isEmpty() ? t : Text("", pattern).arg(out).arg(t);
    return out;
}

} // namespace osc
