#ifndef OSC_SPLITTER_H
#define OSC_SPLITTER_H

#include "OscHkdf.h"
#include "OscJson.h"
#include "OscMfc.h"
#include "OscReaderInfo.h"
#include "OscReply.h"
#include "OscText.h"

#include <string>
#include <vector>

namespace osc {

// Bambu Lab read; never sent to a reader
inline constexpr char CmdBambuRead[] = "bamburead";
inline constexpr char KeyBlocks[] = "blocks"; // its reply: 64 hex blocks

// Line with the longest id the sender adds
int lineSize(JsonObject command);

// One single failure ends no command.
// Never final steps, block 0, NFC-V passwords
class Repeat
{
public:
    // Every command as it goes out
    void sent(const JsonObject &command, int maxLine);
    // true: send command() once more
    bool wants(const Reply &reply);
    const JsonObject &command() const { return m_command; }
    // Which one counts after wants()
    const Reply &counting(const Reply &reply) const;
    // After the end: it may hold a password
    void wipe();

private:
    JsonObject m_command;
    Reply m_first; // failure that led to the repetition
    int m_maxLine = 0;
};

// One caller command as several reader commands
class Splitter
{
public:
    // What to do now
    struct Next
    {
        bool send = false;  // command, else finished with reply
        JsonObject command;
        Reply reply;           // for the caller
        Text error;            // its SP_KEY_ERROR unless empty
        bool uidFound = false; // expected tag found, expect any again
        Text log;
        int done = 0; // progress, unless total is 0
        int total = 0;
    };

    enum class Plan {
        Whole,   // send the command as it is
        Split,   // go on with first()
        Refused, // too long, see error
    };

    static constexpr int TagWaitMs = 10000; // default of "timeout", PROTOCOL.md

    explicit Splitter(HmacSha256 hmac) : m_hmac(std::move(hmac)) {}

    // tagWaitMs: how long "select" waits, 0: default
    Plan plan(const JsonObject &command, const ReaderInfo &reader, int tagWaitMs, Text *error);
    // After Plan::Whole: the command with its waiting time
    const JsonObject &command() const { return m_s.command; }
    // Until reset(), also after the last answer
    bool isActive() const { return m_s.kind != Kind::None; }
    void reset() { m_s = State(); }
    // The reader told its limit meanwhile
    void setMaxData(int bytes) { m_s.maxData = bytes; }
    // After Plan::Split; nowMs must not wrap around
    Next first(long long nowMs);
    // expectedUid empty: any tag
    Next reply(const Reply &reply, const std::string &expectedUid, long long nowMs);

    // Refuses a tag other than the expected one
    static Reply otherTag(const JsonObject &found, const std::string &expectedUid, Text *error);
    // Why a line cannot go; empty: it fits
    static Text tooLong(std::size_t size, int maxLine);

private:
    enum class Kind { None, Write, MfcRead, NtagRead, BambuRead, Find, Repeat };
    struct State
    {
        Kind kind = Kind::None;
        JsonObject command;              // the caller's
        std::vector<JsonObject> pending; // next commands
        std::string sent;                // name of the last one
        JsonObject sector;               // last read of a Bambu tag
        mfc::Logins logins;              // refused by it
        mfc::Logins reads;               // failed in it
        Reply kept;                      // the answer builds on it
        Bytes data;                      // collected
        std::vector<std::string> blocks; // of a Bambu read
        std::string uid;
        int maxData = 0;
        int done = 0;
        int total = 0;
        int garbled = 0; // answers to the same i15xfer
        long long bytes = 0;
        // Tag search with both air interfaces
        int findMs = 0; // 0: ISO 14443-A only
        long long findStart = 0;
        JsonObject nfcV; // reply for the tag found
    };
    // The reply at hand, or one made here
    struct Made
    {
        Reply reply;
        Text error;
    };

    static Made refusal(const char *code, const Text &text);
    // Not translated, as the reader's own texts
    static Made refusal(const char *code, const std::string &text);
    Next send(Next next, JsonObject command);
    Next sendPending(Next next);
    Next finish(Next next, Made made) const;
    JsonObject findRequest(const char *cmd, long long nowMs) const;
    // true: "select" answered, false: next has a request
    bool findTag(const Reply &reply, const std::string &expectedUid, long long nowMs, Next *next,
                 Made *current);
    // true: go on, false: next is finished
    bool takeBambu(const Made &current, Next *next);

    HmacSha256 m_hmac;
    State m_s;
};

} // namespace osc

#endif // OSC_SPLITTER_H
