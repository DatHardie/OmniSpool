#ifndef OSD_SENT_H
#define OSD_SENT_H

#include <cstdint>
#include <memory>

// Copy of the panel's memory; only what differs is sent
namespace osd::ui {

class Sent
{
public:
    // Without memory (width * height), everything is sent
    Sent(std::uint16_t *memory, int width, int height);

    struct Window
    {
        int x1, x2, row, rows;
        const std::uint16_t *pixels;
    };
    static constexpr int MaxRows = 8; // of one window
    // The next rows from pixels, moved together there; false: unchanged
    bool changed(int x1, int x2, int row, int rows, std::uint16_t *pixels, Window *window);
    // The panel may hold something else
    void forget();

private:
    std::uint16_t *m_memory;
    int m_width, m_height;
    std::unique_ptr<bool[]> m_known; // rows
};

} // namespace osd::ui

#endif // OSD_SENT_H
