#include "OsdSent.h"

#include <algorithm>
#include <cstring>

namespace osd::ui {

Sent::Sent(std::uint16_t *memory, int width, int height)
    : m_memory(memory), m_width(width), m_height(height), m_known(new bool[static_cast<size_t>(height)]())
{
}

bool Sent::changed(int x1, int x2, int row, int rows, std::uint16_t *pixels, Window *window)
{
    const int width = x2 - x1 + 1;
    const auto rowBytes = static_cast<size_t>(width) * 2;
    int left = width, right = -1;
    for (int i = 0; i < rows; ++i) {
        const std::uint16_t *now = pixels + i * width;
        const std::uint16_t *before = m_memory ? m_memory + (row + i) * m_width + x1 : nullptr;
        if (!before || !m_known[row + i]) {
            left = 0;
            right = width - 1;
            break;
        }
        if (memcmp(now, before, rowBytes) == 0)
            continue;
        left = static_cast<int>(std::mismatch(now, now + left, before).first - now);
        int last = width - 1;
        while (last > right && now[last] == before[last])
            --last;
        right = std::max(right, last);
    }
    if (right < 0)
        return false;
    const auto bytes = static_cast<size_t>(right - left + 1) * 2;
    for (int i = 0; i < rows; ++i) {
        std::uint16_t *to = pixels + i * (right - left + 1);
        memmove(to, pixels + i * width + left, bytes);
        if (m_memory)
            memcpy(m_memory + (row + i) * m_width + x1 + left, to, bytes);
        if (width == m_width)
            m_known[row + i] = true;
    }
    *window = {x1 + left, x1 + right, row, rows, pixels};
    return true;
}

void Sent::forget()
{
    std::fill_n(m_known.get(), m_height, false);
}

} // namespace osd::ui
