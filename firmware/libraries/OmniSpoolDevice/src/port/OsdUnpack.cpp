#if defined(ARDUINO_ARCH_ESP32)
#include "OsdUnpack.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "miniz.h"

namespace osd {

namespace {

class RomUnpacker : public osc::Unpacker
{
public:
    void start(Format format, Take take) override
    {
        m_take = std::move(take);
        m_gzip = format == Format::Gzip;
        m_state = m_gzip ? State::Head : State::Content;
        m_head.clear();
        m_at = m_used = 0;
        tinfl_init(m_decoder.get());
    }

    bool feed(const char *data, std::size_t size) override
    {
        m_used = 0;
        if (m_state == State::Head)
            head(data, size);
        if (m_state == State::Content)
            content(reinterpret_cast<const std::uint8_t *>(data), size);
        if (m_state == State::Sum) {
            const std::size_t some = std::min(m_left, size - m_used);
            m_used += some;
            m_left -= some;
            m_state = m_left > 0 ? State::Sum : State::Done;
        }
        return m_state != State::Bad;
    }

    bool isComplete() const override { return m_state == State::Done; }
    std::size_t used() const override { return m_used; }

private:
    enum class State { Head, Content, Sum, Done, Bad };
    static constexpr std::size_t MaxHead = 4096, Window = TINFL_LZ_DICT_SIZE;

    // Of gzip
    void head(const char *data, std::size_t size)
    {
        m_head.append(data, size);
        const std::size_t end = headBytes();
        if (end == 0) {
            m_used = size;
            m_state = m_head.size() < MaxHead ? State::Head : State::Bad;
            return;
        }
        m_state = end == std::string::npos ? State::Bad : State::Content;
        if (m_state == State::Content)
            m_used = size - (m_head.size() - end);
    }

    // 0: incomplete, npos: no gzip
    std::size_t headBytes() const
    {
        enum { HasSum = 2, HasExtra = 4, HasName = 8, HasComment = 16 };
        if (m_head.size() < 10)
            return 0;
        if (m_head.compare(0, 3, "\x1F\x8B\x08") != 0)
            return std::string::npos;
        const int flags = m_head[3];
        std::size_t at = 10;
        if (flags & HasExtra) {
            if (m_head.size() < 12)
                return 0;
            at += 2 + static_cast<std::uint8_t>(m_head[10]) + 256 * static_cast<std::uint8_t>(m_head[11]);
        }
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

    void content(const std::uint8_t *data, std::size_t size)
    {
        const mz_uint32 flags = TINFL_FLAG_HAS_MORE_INPUT | (m_gzip ? 0 : TINFL_FLAG_PARSE_ZLIB_HEADER);
        for (tinfl_status status = TINFL_STATUS_HAS_MORE_OUTPUT; status == TINFL_STATUS_HAS_MORE_OUTPUT;) {
            std::size_t in = size - m_used, out = Window - m_at;
            status = tinfl_decompress(m_decoder.get(), data + m_used, &in, m_window.get(), m_window.get() + m_at, &out, flags);
            m_used += in;
            const bool taken = out == 0 || m_take(reinterpret_cast<const char *>(m_window.get()) + m_at, out);
            m_at = (m_at + out) % Window;
            if (!taken || status < TINFL_STATUS_DONE) {
                m_state = State::Bad;
            } else if (status == TINFL_STATUS_DONE) {
                // Read ahead: part of gzip's sum and size
                m_left = m_gzip ? 8 - m_decoder->m_num_bits / 8 : 0;
                m_state = State::Sum;
            }
            if (m_state == State::Bad)
                return;
        }
    }

    Take m_take;
    std::unique_ptr<tinfl_decompressor> m_decoder = std::make_unique<tinfl_decompressor>();
    std::unique_ptr<std::uint8_t[]> m_window = std::make_unique<std::uint8_t[]>(Window);
    State m_state = State::Bad; // until start()
    bool m_gzip = false;
    std::string m_head;
    std::size_t m_at = 0, m_used = 0, m_left = 0;
};

} // namespace

std::unique_ptr<osc::Unpacker> newUnpacker()
{
    return std::make_unique<RomUnpacker>();
}

} // namespace osd
#endif
