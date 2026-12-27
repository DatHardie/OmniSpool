#ifndef OSC_MFCRESET_H
#define OSC_MFCRESET_H

#include "OscBytes.h"
#include "OscJob.h"
#include "OscMfc.h"
#include "OscReply.h"
#include "OscText.h"

#include <string>
#include <vector>

// MIFARE Classic sectors back to transport state
namespace osc::mfcreset {

// How a sector trailer reaches transport state
enum class TrailerWrite {
    KeyA,         // one write with key A
    KeyB,         // one write with key B
    KeyBThenKeyA, // key B sets bits, key A keys
    Keep          // already transport, not written
};

struct Request
{
    std::string uid;
    int tagBlocks = 0;
    std::vector<std::vector<Bytes>> keysA; // per sector, tried in order
    std::vector<std::vector<Bytes>> keysB; // per sector, may be empty
    std::vector<TrailerWrite> trailers;    // per sector; empty: all KeyA
    bool isClone = false; // probed once before the start

    void wipeKeys();
};

// Resets sector by sector
// Failure code: write_failed once something was sent
class Job
{
public:
    // Fails at once if the request is invalid
    JobNext start(Request request);
    JobNext reply(const Reply &reply);
    // The command could not be sent
    JobNext notSent();
    // Timeout, or the connection closed
    JobNext noAnswer();
    // After the end
    void wipeKeys() { m_request.wipeKeys(); }

private:
    enum class State { Idle, Trailer, Bits, Unlock, Look, Data, Check, Present };

    JobNext send(State state, JsonObject command);
    Text stepText(State state) const;
    JobNext write(State state, int block, const Bytes &data, const Bytes &key, bool keyB = false);
    TrailerWrite trailerWrite() const;
    JobNext startSector();
    JobNext writeTrailer();
    JobNext writeKeyB();
    JobNext writeKeys();
    // The command that is out
    JobNext again(bool repeated);
    JobNext readTrailer(State state);
    JobNext writeDataBlocks();
    JobNext tryKeyB(const Reply &last);
    JobNext nextKeyB(const Reply &last);
    // Lost: goes on once the tag is back
    JobNext failChecked(const Text &error);
    JobNext present();
    JobNext goOn();
    JobNext fail(const Text &error);

    Request m_request;
    State m_state = State::Idle;
    int m_sector = 0;
    size_t m_keyA = 0;
    size_t m_keyB = 0;
    mfc::Logins m_logins;    // of the command that is out
    bool m_repeated = false; // the write that is out
    bool m_unsure = false;   // key B write failed, perhaps stored
    Reply m_refusal;         // last write_failed
    bool m_written = false; // or it may be
    std::string m_code;     // failure while nothing is written
    int m_returns = 0;       // of the tag, in this sector
    bool m_returned = false; // is the sector reset already
    Text m_pendingError; // shown if it slips on and on
};

} // namespace osc::mfcreset

#endif // OSC_MFCRESET_H
