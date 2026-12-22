#if defined(ARDUINO_ARCH_ESP32)
#include "OsdLink.h"

namespace osd {

namespace {
// A request under way and an abandoned one
constexpr size_t RequestBytes = 1024;
constexpr size_t ReplyBytes = 4096;
constexpr size_t LongestReply = 16384;
constexpr TickType_t WriteTicks = pdMS_TO_TICKS(2000); // the UI task redraws
} // namespace

bool Link::begin()
{
    m_requests = xStreamBufferCreate(RequestBytes, 1);
    m_replies = xStreamBufferCreate(ReplyBytes, 1);
    return m_requests && m_replies;
}

void Link::end()
{
    m_requests = nullptr; // a few KB, once
    m_replies = nullptr;
}

int Link::available()
{
    if (!m_requests)
        return 0;
    return static_cast<int>(xStreamBufferBytesAvailable(m_requests)) + (m_peeked >= 0 ? 1 : 0);
}

int Link::read()
{
    if (m_peeked >= 0) {
        const int byte = m_peeked;
        m_peeked = -1;
        return byte;
    }
    std::uint8_t byte = 0;
    return m_requests && xStreamBufferReceive(m_requests, &byte, 1, 0) == 1 ? byte : -1;
}

int Link::peek()
{
    if (m_peeked < 0)
        m_peeked = read();
    return m_peeked;
}

size_t Link::write(const std::uint8_t *data, size_t size)
{
    // Lost bytes spoil one line: request times out
    return m_replies ? xStreamBufferSend(m_replies, data, size, WriteTicks) : 0;
}

bool Link::send(const std::string &line)
{
    const std::string text = line + '\n';
    if (!m_requests || xStreamBufferSpacesAvailable(m_requests) < text.size())
        return false;
    return xStreamBufferSend(m_requests, text.data(), text.size(), 0) == text.size();
}

bool Link::receive(std::string *line)
{
    std::uint8_t part[128];
    // Up to one line feed, rest stays buffered
    for (;;) {
        const size_t end = m_line.find('\n');
        if (end != std::string::npos) {
            *line = m_line.substr(0, end);
            m_line.erase(0, end + 1);
            return true;
        }
        const size_t n = m_replies ? xStreamBufferReceive(m_replies, part, sizeof part, 0) : 0;
        if (n == 0)
            return false;
        if (m_line.size() > LongestReply)
            m_line.clear();
        m_line.append(reinterpret_cast<const char *>(part), n);
    }
}

Link &screenLink()
{
    static Link link;
    return link;
}

} // namespace osd
#endif
