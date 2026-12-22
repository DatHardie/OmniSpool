#ifndef OSD_TRANSFER_H
#define OSD_TRANSFER_H

#include "OsdPasswords.h"

#include <OmniSpoolCore.h>

#include <string>
#include <vector>

namespace osd {

// Tag passwords from the PC, command pwdsave
// Asks on the screen, saves like an import
// No input, output or clock of its own
class Transfer
{
public:
    struct Line
    {
        int index = 0, count = 1; // of all lines
        osc::pwexport::Password password;
        std::string uid; // tag that has it, empty: none
        long long waitMs = 0; // for the user, last line
    };
    struct Answer
    {
        std::string code; // SP_ERR_*, empty: fine
        osc::Text message;
        bool saved = false; // all lines
        int added = 0, renamed = 0;
    };
    enum class Asks { Nothing, Save, Key };
    static constexpr int MaxLines = 511; // more never fit into a record
    static constexpr long long GapMs = 10000; // between two lines

    explicit Transfer(Passwords *passwords) : m_passwords(passwords) {}
    ~Transfer() { osc::pwexport::wipe(&m_content); }
    Transfer(const Transfer &) = delete;
    Transfer &operator=(const Transfer &) = delete;

    // One at a time; takeAnswer(), for the last one later
    void add(Line *line, long long nowMs); // wipes it
    void cancel(); // the PC does not wait any more
    void drop(); // the lines so far
    void tick(long long nowMs);
    bool takeAnswer(Answer *answer);

    Asks asks() const { return m_asks; }
    unsigned revision() const { return m_revision; } // changes with asks()
    std::vector<std::string> names() const;
    void answer(bool yes);

private:
    void end(const char *code, const osc::Text &message);

    Passwords *m_passwords;
    osc::pwexport::Content m_content; // lines so far
    int m_next = 0, m_count = 0;
    long long m_untilMs = 0; // next line or answer
    Asks m_asks = Asks::Nothing;
    unsigned m_revision = 0;
    bool m_answered = false;
    Answer m_answer;
};

} // namespace osd

#endif // OSD_TRANSFER_H
