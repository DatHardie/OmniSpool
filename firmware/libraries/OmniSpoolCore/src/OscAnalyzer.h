#ifndef OSC_ANALYZER_H
#define OSC_ANALYZER_H

#include "OscBambu.h"
#include "OscHkdf.h"
#include "OscJson.h"
#include "OscMfc.h"
#include "OscReply.h"
#include "OscTagAnalysis.h"
#include "OscTagKeys.h"
#include "OscText.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace osc {

// Reads a tag with known keys, never writes
class Analyzer
{
public:
    struct Hooks
    {
        HmacSha256 hmac;
        JsonParser parseJson;
        const opt::Spec *openPrintTag = nullptr; // for details
        // Saved Bambu Lab dump; may be null
        std::function<bambu::Dump(const std::string &uid)> dump;
        // ReaderInfo::hasFullRaw() of the current reader
        std::function<bool()> fullRaw;
        int type5MaxBlocks = 0; // more: refused, 0: no limit
    };

    // What to do now
    struct Next
    {
        enum class Kind {
            Send,      // command, then reply()
            Passwords, // look up report().identity.uid, then passwords()
            Finished,  // report() and keys() are complete
            Failed,    // error and code
        };
        Kind kind = Kind::Finished;
        JsonObject command;
        std::vector<std::string> quiet; // expected error codes
        Text step;                      // for the status bar
        int done = 0;                   // progress, unless total is 0
        int total = 0;
        Text error;
        std::string code; // the reader's, "busy", "no_answer" or "failed"
    };

    explicit Analyzer(Hooks hooks) : m_hooks(std::move(hooks)) {}

    // moreKeys: also tried
    Next start(const tagkeys::Keys &moreKeys);
    Next reply(const Reply &reply);
    // saved: PWD + PACK each
    // tryLimited: one try despite AUTHLIM
    Next passwords(const std::vector<Bytes> &saved, bool tryLimited = true);
    // The command could not be sent
    Next notSent();
    // Timeout, or the connection closed
    Next noAnswer();

    const taganalysis::Report &report() const { return m_report; }
    const tagkeys::Keys &keys() const { return m_keys; }
    // The report keeps only that one fitted
    void wipePasswords();

private:
    enum class State { Idle, Select, Keys, ReadSector, ReadTrailer, CheckKeyB, ProbeBlock0, NtagRead,
                       ProbeType, Type2Read, Type5Info, Type5Size, Type5Read, Type5Nxp, Type5Sig };

    static bool isType5(State state) { return state >= State::Type5Info; }
    static bool readsClassic(State state)
    {
        return state == State::ReadSector || state == State::ReadTrailer || state == State::CheckKeyB
               || state == State::ProbeType;
    }
    Next send(State state, JsonObject command);
    Text stepText(State state) const;
    Next onSelected(const Reply &reply);
    Next readSector();
    Next readTrailer();
    Next takeTrailer(const Bytes &trailer);
    Next checkKeyB();
    Next nextSector();
    JsonObject readCommand(int block, int count) const; // with the candidate
    void firstCandidate(const std::vector<tagkeys::Key> &keys, tagkeys::Source preferred);
    Next readNtag();
    Next onNtag(const Reply &reply);
    Next probeType();
    // Type 2 tag that names no chip
    Next readType2();
    Next onType2(const Reply &reply, const Bytes &frame);
    Next probeBlock0();
    Next startType5();
    // The last NFC-V read once more
    Next readAgain(const std::string &code);
    Next readType5();
    Next onType5(const Bytes &data);
    // SLIX2: page protection, signature, then finish
    Next readNxpInfo();
    Next readSignature();
    void progress(int done, int total);
    Next finish();
    Next fail(const Text &error, const std::string &code);

    Hooks m_hooks;
    State m_state = State::Idle;
    taganalysis::Report m_report;
    tagkeys::Keys m_keys;
    tagkeys::Keys m_moreKeys;
    std::vector<tagkeys::Key> m_candidates;
    int m_done = 0; // progress for the next answer
    int m_total = 0;
    int m_sector = 0;
    int m_candidate = 0;
    bool m_again = false; // second look at unknown keys
    int m_typeProbe = 0; // key of the wrong-type probe
    mfc::Logins m_logins; // of the probe that is out
    mfc::Logins m_reads;  // failed: the MIFARE Classic read
    int m_password = -1; // NTAG: -1 without password
    size_t m_saved = 0;  // NTAG: without the factory password
    bool m_tryLimited = true;
    // NFC-V: request, abilities of the tag
    JsonObject m_sent;  // last read
    std::string m_lost; // why it is out again
    int m_count = 0;   // blocks asked for
    int m_singles = 0; // blocks left to read one by one
    bool m_singleFailed = false;
    bool m_multiple = true; // READ MULTIPLE BLOCKS
    bool m_option = true;   // lock status with the data
    bool m_optionWorks = false;
    bool m_plainWorks = false;
    int m_sigTries = 0; // sent: READ SIGNATURE, NXP system information
    int m_readTries = 0; // garbled or lost answers in a row
    tagkeys::Source m_preferA = tagkeys::Source::Transport;
    tagkeys::Source m_preferB = tagkeys::Source::Transport;
};

} // namespace osc

#endif // OSC_ANALYZER_H
