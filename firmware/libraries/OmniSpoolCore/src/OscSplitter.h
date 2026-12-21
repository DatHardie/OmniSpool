#ifndef OSC_SPLITTER_H
#define OSC_SPLITTER_H

#include "OscHkdf.h"
#include "OscJson.h"
#include "OscReaderInfo.h"
#include "OscReply.h"
#include "OscText.h"

#include <optional>
#include <string>
#include <vector>

namespace osc {

// Bambu Lab read; never sent to a reader
inline constexpr char CmdBambuRead[] = "bamburead";
inline constexpr char KeyBlocks[] = "blocks"; // its reply: 64 hex blocks
// "select" reply for NFC-V: system information as hex
inline constexpr char KeySystemInfo[] = "sysinfo";

// One caller command as several reader commands
class Splitter
{
public:
    // Reply for the caller: reader reply plus changes
    struct Answer
    {
        enum class From { Nothing, Kept, Current };
        From from = From::Nothing;
        JsonObject set;
        std::vector<std::string> removed;
        std::optional<std::vector<std::string>> blocks; // KeyBlocks
        Text error; // SP_KEY_ERROR unless empty
    };

    // What to do now
    struct Next
    {
        bool send = false;  // command, else finished with answer
        JsonObject command;
        Answer answer;
        bool keep = false;  // Answer::From::Kept is this reply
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

    explicit Splitter(HmacSha256 hmac) : m_hmac(std::move(hmac)) {}

    // tagWaitMs: how long "select" waits, 0: default
    Plan plan(const JsonObject &command, const ReaderInfo &reader, int tagWaitMs, Text *error);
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
    static Answer otherTag(const JsonObject &found, const std::string &expectedUid);

private:
    enum class Kind { None, Write, MfcRead, NtagRead, BambuRead, Find };
    struct State
    {
        Kind kind = Kind::None;
        JsonObject command;              // the caller's
        std::vector<JsonObject> pending; // next commands
        std::string sent;                // name of the last one
        Bytes data;                      // collected
        std::vector<std::string> blocks; // of a Bambu read
        std::string uid;
        int maxData = 0;
        int done = 0;
        int total = 0;
        long long bytes = 0;
        // Tag search with both air interfaces
        int findMs = 0; // 0: ISO 14443-A only
        long long findStart = 0;
        JsonObject nfcV; // reply for the tag found
    };
    // The reply at hand, or one made here
    struct Current
    {
        Answer answer;
        JsonObject message;
    };

    static Current made(const Answer &answer);
    Next send(Next next, JsonObject command);
    Next sendPending(Next next);
    Next finish(Next next, Answer answer) const;
    JsonObject findRequest(const char *cmd, long long nowMs) const;
    // true: "select" answered, false: next has a request
    bool findTag(const Reply &reply, const std::string &expectedUid, long long nowMs, Next *next,
                 Current *current);
    // true: go on, false: next is finished
    bool takeBambu(const Current &current, Next *next);

    HmacSha256 m_hmac;
    State m_s;
};

} // namespace osc

#endif // OSC_SPLITTER_H
