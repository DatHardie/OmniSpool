#ifndef OSD_TRANSFER_H
#define OSD_TRANSFER_H

#include "OsdPasswords.h"
#include "OsdSpoolman.h"

#include <OmniSpoolCore.h>

#include <string>
#include <vector>

namespace osd {

// Tag passwords from the PC, command pwdsave
// Asks on the screen, saves like an import
// Spoolman server, command spoolsave, saved as typed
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
    struct Server
    {
        std::string address, user, password;
        long long waitMs = 0; // for the user
    };
    struct Answer
    {
        std::string code; // SP_ERR_*, empty: fine
        osc::Text message;
        bool saved = false; // all lines, or the server
        int added = 0, renamed = 0;
    };
    enum class Asks { Nothing, Save, Key };
    static constexpr long long GapMs = 10000; // between two lines

    Transfer(Passwords *passwords, Spoolman *spoolman) : m_passwords(passwords), m_spoolman(spoolman) {}
    ~Transfer() { drop(); }
    Transfer(const Transfer &) = delete;
    Transfer &operator=(const Transfer &) = delete;

    // One at a time; takeAnswer(), the last later
    void add(Line *line, long long nowMs); // wipes it
    void add(Server *server, long long nowMs); // wipes the password
    void cancel(); // the PC does not wait any more
    void drop(); // the lines so far
    void tick(long long nowMs);
    bool takeAnswer(Answer *answer);

    Asks asks() const { return m_asks; }
    unsigned revision() const { return m_revision; } // changes with asks()
    bool isServer() const { return !m_server.address.empty(); } // else passwords
    const Server &server() const { return m_server; }
    std::vector<std::string> names() const;
    void answer(bool yes);

private:
    void end(const char *code, const osc::Text &message);

    Passwords *m_passwords;
    Spoolman *m_spoolman;
    osc::pwexport::Content m_content; // lines so far
    Server m_server; // no address: none
    int m_next = 0, m_count = 0;
    long long m_untilMs = 0; // next line or answer
    Asks m_asks = Asks::Nothing;
    unsigned m_revision = 0;
    bool m_answered = false;
    Answer m_answer;
};

} // namespace osd

#endif // OSD_TRANSFER_H
