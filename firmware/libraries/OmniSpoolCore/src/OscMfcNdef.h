#ifndef OSC_MFCNDEF_H
#define OSC_MFCNDEF_H

#include "OscBytes.h"
#include "OscJob.h"
#include "OscMfc.h"
#include "OscReply.h"
#include "OscText.h"

#include <string>
#include <vector>

// NDEF on MIFARE Classic via mfcread/mfcwrite
namespace osc::mfcndef {

enum class Kind { Read, Write, Protect };

struct Request
{
    Kind kind = Kind::Read;
    std::string uid;
    int tagBlocks = 0;
    Bytes message; // Write
    mfc::Protection protection = mfc::Protection::None;
    bool keepProtection = false;       // Write: protection as found
    Bytes newKeyB;                     // Password
    std::vector<Bytes> keyBCandidates; // current key B, tried in order

    void wipeKeys();
};

struct Outcome
{
    bool ok = false;
    Text error;
    std::string code; // failure; write_failed: something was sent
    Bytes message;    // Read: the NDEF message
    // After Read, Write: protection of the NDEF sectors
    bool protectionKnown = false;
    mfc::Protection protection = mfc::Protection::None;
    // MAD sectors that kept their own key B
    std::vector<int> keptMad;
    // A permanent lock began, then stopped
    bool lockIncomplete = false;
    // Data written, no lock command reached the tag
    bool notLocked = false;
    bool silent = false; // no answer, the sender logged it
};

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

    // Complete after the end
    const Outcome &outcome() const { return m_out; }
    // After the end
    void wipeKeys();

private:
    enum class State {
        Idle, ReadMad, ReadMad2, CheckBlank, CheckFormatted, ReadNdef, CheckLock, ReadMadLock, FindKeyB, Write
    };
    struct Key
    {
        Bytes key;
        bool b = false;
        bool operator==(const Key &o) const { return b == o.b && key == o.key; }
    };
    struct Range
    {
        int block = 0;
        int count = 0;
    };

    JobNext send(State state, JsonObject command);
    // Counts sectors: checked, logged in, written, locked
    void count(JobNext *next) const;
    Text stepText(State state, const JsonObject &command) const;
    JobNext read(State state, int block, int count, const Bytes &key, bool keyB = false);
    JobNext afterMad();
    JobNext readNextRange();
    JobNext takeNdef(const Bytes &data);
    JobNext checkBlank(int block, const Bytes &data);
    JobNext onBlankAuthFailed();
    JobNext checkFormatted(int sector, const Bytes &trailer);
    JobNext nextBlankRange();
    JobNext failNotBlank(int sector);
    JobNext checkWritable(const Bytes &trailer);
    // A lock that stopped: only the missing trailers
    JobNext resumeLock();
    JobNext afterLockedData(bool found, const Bytes &message);
    JobNext onMadTrailer(const Bytes &trailer);
    void ndefRanges(const std::vector<int> &sectors);
    // Every key B before the first write
    JobNext findKeysB(std::vector<int> sectors);
    JobNext tryNextKeyB();
    JobNext onKeyB(bool accepted, const Bytes &trailer);
    JobNext keysFound();
    void splitAtBlankSectors();
    JobNext startWrites(const std::vector<Key> &keys);
    bool locks() const; // for good, after the data
    JobNext startLock();
    JobNext writeNext();
    // Part of the current write
    bool isWriting(int block) const;
    JobNext onWriteAuthFailed(int block);
    // Again, from the sector of this block
    JobNext writeAgain(int block);
    // The current write reached the tag
    void sent();
    JobNext writeFailed(const Text &error);
    JobNext failSectorKey(int sector);
    // No code: the one of the reader
    JobNext fail(const Text &error, const std::string &code = {});
    JobNext succeed();

    Request m_request;
    Outcome m_out;
    std::vector<Text> m_log;
    std::string m_replyCode; // last error of the reader
    bool m_written = false;  // a write reached the tag
    bool m_resume = false;   // finish a lock that stopped
    std::vector<int> m_toLock; // resume: sectors without the lock
    size_t m_madTrailer = 0;
    State m_state = State::Idle;
    mfc::Layout m_layout;
    Bytes m_mad1;
    Bytes m_mad2;
    std::vector<Range> m_ranges;
    size_t m_range = 0;
    Bytes m_area;
    std::vector<Bytes> m_candidates;
    size_t m_candidate = 0;
    std::vector<int> m_keySectors; // sectors whose key B is needed
    size_t m_keySector = 0;
    Bytes m_firstKey;    // key B of the first of them
    Bytes m_passwordKey; // first one that is no transport key
    std::vector<mfc::Write> m_writes;
    size_t m_write = 0;
    int m_sectors = 0; // to write, before the lock
    std::vector<Key> m_keys;
    size_t m_key = 0;
    size_t m_tried = 0;           // keys refused by the current sector
    Range m_asked;                // last read command
    Bytes m_askedKey;
    mfc::Logins m_logins;         // of the current key
    mfc::Logins m_reads;          // failed: the last read command
    bool m_repeated = false;      // the current write
    std::vector<int> m_formatted; // no MAD, but these are formatted
    bool m_locking = false;       // second pass: final trailers
    bool m_lockSent = false;      // one of them reached the tag
};

} // namespace osc::mfcndef

#endif // OSC_MFCNDEF_H
