#ifndef OSD_READER_H
#define OSD_READER_H

#include <OmniSpoolCore.h>

#include <functional>
#include <optional>
#include <string>

namespace osd {

// Text in the language of the device
using Render = std::function<std::string(const osc::Text &)>;

// One line of the reader part, already parsed
struct Incoming
{
    enum class Kind { Other, Reply, Progress, Identity };
    Kind kind = Kind::Other;
    int id = 0; // of the request, 0: none
    osc::Reply reply;
    osc::ReaderInfo info; // Identity: reply to ping
    int done = 0;
    int total = 0;
};

// One command at a time, reader part
class Reader
{
public:
    // One search for a tag: the PC waits
    static constexpr int SearchMs = 1000;

    Reader(osc::HmacSha256 hmac, Render render) : m_splitter(std::move(hmac)), m_render(std::move(render)) {}

    // Limits and abilities from "ping"
    void setInfo(const osc::ReaderInfo &info) { m_info = info; }
    const osc::ReaderInfo &info() const { return m_info; }

    // tagWaitMs: for commands that wait for a tag
    // false: too long, error says why
    bool start(const osc::JsonObject &command, int tagWaitMs, long long nowMs, osc::Text *error);
    bool isBusy() const { return m_id != 0; }
    // Is this the request under way?
    bool isCurrent(int id) const { return id != 0 && id == m_id; }
    // Next line to send, empty: none
    std::string takeLine();
    // The whole reply, once it is complete
    std::optional<osc::Reply> received(const Incoming &message, long long nowMs);
    // Several parts: they count, not the reader
    bool isSplit() const { return m_splitter.isActive(); }
    // Progress of a command in several parts
    int done() const { return m_done; }
    int total() const { return m_total; }
    // true, once: no answer in time
    bool timedOut(long long nowMs);
    // Its reply counts no longer
    void abandon();

private:
    void send(osc::JsonObject command, long long nowMs);

    osc::Splitter m_splitter;
    osc::Repeat m_repeat; // of every command
    Render m_render;
    osc::ReaderInfo m_info;
    std::string m_line;
    std::string m_sent;        // again, until the tag is back
    long long m_searchEnd = 0; // 0: one search only
    int m_id = 0; // of the request under way
    int m_lastId = 0;
    int m_tagWaitMs = 0;
    int m_done = 0;
    int m_total = 0;
    long long m_deadline = 0;
};

} // namespace osd

#endif // OSD_READER_H
