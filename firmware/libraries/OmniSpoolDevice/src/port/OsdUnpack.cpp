#if defined(ARDUINO_ARCH_ESP32)
#include "OsdUnpack.h"

#include <OmniSpoolCore.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "miniz.h"

namespace osd {

namespace {

// Decoder of the ROM
class Unpacker
{
public:
    Unpacker(Pieces take, bool gzip) : m_take(std::move(take)), m_gzip(gzip), m_started(!gzip)
    {
        tinfl_init(m_state.get());
    }

    bool add(const char *data, std::size_t size)
    {
        if (!m_started) {
            m_head.append(data, size);
            const std::size_t head = headBytes();
            if (head == 0)
                return m_head.size() < MaxHead;
            m_started = head <= m_head.size();
            const osc::Bytes rest = m_head.substr(std::min(head, m_head.size()));
            return m_started && unpack(reinterpret_cast<const std::uint8_t *>(rest.data()), rest.size());
        }
        return unpack(reinterpret_cast<const std::uint8_t *>(data), size);
    }

private:
    static constexpr std::size_t MaxHead = 4096, Window = TINFL_LZ_DICT_SIZE;

    // 0: incomplete, npos: no gzip
    std::size_t headBytes() const
    {
        enum { HasSum = 2, HasExtra = 4, HasName = 8, HasComment = 16 };
        if (m_head.size() < 12)
            return 0;
        if (m_head.compare(0, 3, "\x1F\x8B\x08") != 0)
            return std::string::npos;
        const int flags = m_head[3];
        std::size_t at = 10;
        if (flags & HasExtra)
            at += 2 + static_cast<std::uint8_t>(m_head[10]) + 256 * static_cast<std::uint8_t>(m_head[11]);
        for (const int text : {HasName, HasComment}) {
            if (!(flags & text))
                continue;
            const std::size_t end = m_head.find('\0', at);
            if (end == std::string::npos)
                return 0;
            at = end + 1;
        }
        at += flags & HasSum ? 2 : 0;
        return at <= m_head.size() ? at : 0;
    }

    bool unpack(const std::uint8_t *data, std::size_t size)
    {
        const mz_uint32 flags = TINFL_FLAG_HAS_MORE_INPUT | (m_gzip ? 0 : TINFL_FLAG_PARSE_ZLIB_HEADER);
        while (!m_done) {
            std::size_t in = size, out = Window - m_at;
            const tinfl_status status = tinfl_decompress(m_state.get(), data, &in, m_window.get(), m_window.get() + m_at,
                                                         &out, flags);
            data += in;
            size -= in;
            if (out && !m_take(reinterpret_cast<const char *>(m_window.get()) + m_at, out))
                return false;
            m_at = (m_at + out) % Window;
            m_done = status == TINFL_STATUS_DONE; // the sum of gzip is not needed
            if (status < TINFL_STATUS_DONE)
                return false;
            if (status == TINFL_STATUS_NEEDS_MORE_INPUT)
                break;
        }
        return true;
    }

    Pieces m_take;
    std::unique_ptr<tinfl_decompressor> m_state = std::make_unique<tinfl_decompressor>();
    std::unique_ptr<std::uint8_t[]> m_window = std::make_unique<std::uint8_t[]>(Window);
    std::size_t m_at = 0;
    osc::Bytes m_head;
    const bool m_gzip;
    bool m_started, m_done = false;
};

Pieces unpacker(Pieces take, bool gzip)
{
    return [u = std::make_shared<Unpacker>(std::move(take), gzip)](const char *data, std::size_t size) {
        return u->add(data, size);
    };
}

} // namespace

Pieces gunzip(Pieces take)
{
    return unpacker(std::move(take), true);
}

Pieces inflate(Pieces take)
{
    return unpacker(std::move(take), false);
}

} // namespace osd
#endif
