#ifndef OSC_OPENSPOOLFLOW_H
#define OSC_OPENSPOOLFLOW_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscFlow.h"
#include "OscJson.h"
#include "OscMfcNdef.h"
#include "OscNtag.h"
#include "OscOpenSpool.h"
#include "OscPasswordNames.h"
#include "OscReply.h"
#include "OscTagAnalysis.h"
#include "OscTagIdentity.h"
#include "OscTagProtection.h"
#include "OscText.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace osc::openspool {

#if OSC_FEATURE_READ_FLOWS
// Reads OpenSpool data from NTAG or MIFARE Classic
class ReadFlow
{
public:
    struct Result
    {
        tagid::Identity identity; // empty with old firmware
        ntag::TagInfo ntag;       // NTAG only
        bool protectionKnown = false;
        mfc::Protection protection = mfc::Protection::None;
        Bytes message; // NDEF
        Data data;
    };

    explicit ReadFlow(JsonParser parse) : m_parse(std::move(parse)) {}

    FlowNext start();
    FlowNext reply(const Reply &reply);
    // The command could not be sent
    FlowNext notSent();
    // Timeout, or the connection closed
    FlowNext noAnswer();
    // Run: an mfcndef::Job with this request
    mfcndef::Request request() const;
    // The job did not start
    FlowNext notStarted(const Text &error);
    FlowNext ended(const mfcndef::Outcome &outcome);

    // Complete after the end
    const Result &result() const { return m_result; }

private:
    enum class State { Idle, Select, Ntag, Mfc };

    FlowNext onSelected();
    FlowNext otherTag();
    FlowNext decode(const Bytes &message);
    FlowNext fail(const std::string &code, const Text &error);
    FlowNext failReader(const Reply &reply);

    JsonParser m_parse;
    State m_state = State::Idle;
    Result m_result;
    std::vector<Text> m_log;
};
#endif // OSC_FEATURE_READ_FLOWS

struct WriteRequest
{
    Data data; // not for removeOnly
    TagProtection protection = TagProtection::Keep;
    std::string passwordName; // new password; also tried as the current one
    bool removeOnly = false;
#if OSC_FEATURE_PC_EXTRAS
    // Set: the same filament keeps fields of others
    JsonParser keepsOthers;
    std::string readUid; // the tag the data are from
#endif
};

// Writes OpenSpool data, or removes the password
class WriteFlow
{
public:
    explicit WriteFlow(PasswordNames *names) : m_names(names) {}

    // false: invalid request; then the write gate
    bool start(WriteRequest request, Text *error);
    // Reasons against it, for the write gate
    std::vector<Text> check(const taganalysis::Report &report);
    // The gate refused, or the analysis failed
    FlowNext refused(const std::string &code, const Text &message);
    // The gate cleared the tag
    FlowNext cleared();
    FlowNext answered(bool yes);
    FlowNext reply(const Reply &reply);
    // The command could not be sent
    FlowNext notSent();
    // Timeout, or the connection closed
    FlowNext noAnswer();
    // The saved password: 4 and 2 bytes
    FlowNext fetched(const Bytes &pwd, const Bytes &pack);
    FlowNext notFetched(const Text &error);
    // Run: an mfcndef::Job with this request
    const mfcndef::Request &request() const { return m_job; }
    // The job did not start
    FlowNext notStarted(const Text &error);
    FlowNext ended(const mfcndef::Outcome &outcome);

    const tagid::Identity &identity() const { return m_identity; }
    // On success: as left behind
    TagProtection protection() const { return m_protection; }
    // After the end
    void wipePasswords();

private:
    enum class State { Idle, Checking, Checked, Asking, Select, Inspect, Write, Protect, Unprotect, Lock,
                       FetchKeys, FetchCurrent, FetchNew, Mfc };

    void log(const Text &text);
    FlowNext next(FlowNext::Kind kind);
    FlowNext send(State state, const Text &description, JsonObject command);
    FlowNext fetch(State state, const std::string &name);
    FlowNext select();
    FlowNext handle(const Reply &reply, bool answer);
    FlowNext onSelected(const Reply &reply);
    FlowNext onInspected(const ntag::TagInfo &tag);
    FlowNext fetchKeys();
    FlowNext runMfc();
    FlowNext withTagPassword();
    FlowNext afterTagPassword();
    FlowNext sendProtectionStep();
    void protectedWith(const std::string &uid);
    FlowNext failReader(const std::string &code, bool answer, bool resetHint = false);
    FlowNext fail(const std::string &code, const Text &text, bool resetHint = false);
    // Before the first write; false: not stored
    bool notePassword(const std::string &uid);
    FlowNext failNote();
    FlowNext failWrongPassword();
    FlowNext failNoPassword();
    Question question(const std::vector<std::string> &names) const;
    FlowNext failLock(const Text &reason);
    // Data is written, the protection is not changed
    FlowNext failProtection(const Text &reason, bool resetHint = true);

#if OSC_FEATURE_PC_EXTRAS
    void keepOthers(const taganalysis::Report &report);

    // Of the tag before, for a second try
    std::string m_othersUid;
    Data m_others;
    std::vector<std::string> m_dropped; // names of them
#endif
    PasswordNames *m_names;
    WriteRequest m_request;
    Bytes m_message; // NDEF
    State m_state = State::Idle;
    tagid::Identity m_checked; // the tag the gate saw
    Bytes m_verified;          // its PWD and PACK, if known
    std::vector<Bytes> m_refused; // tried by the gate
    bool m_block0Writable = false;
    bool m_isProtected = false; // NTAG, by an own password
    bool m_isKnown = false;     // the password in use
    bool m_lacksKeyB = false;   // MIFARE Classic: key B fits nowhere
    bool m_newCc = false;       // the tag gets its NDEF format
    bool m_removes = false;     // the tag loses its password
    bool m_isCertified = false; // a TigerTag+ that would lose its signature
    // Other data that writing replaces
    taganalysis::Content m_other = taganalysis::Content::Empty;
    Text m_otherDetail;
    Text m_reason; // the only one against writing
    bool m_resetHelps = false; // as the tag was checked
    bool m_resetNeedsName = false; // only with a saved password
    tagid::Identity m_identity;
    TagProtection m_protection = TagProtection::None;
    ntag::TagInfo m_tag;
    bool m_resumesLock = false; // only the lock is missing
    Bytes m_tagPwd;                     // current NTAG password
    std::vector<std::string> m_toFetch; // names left
    std::map<std::string, Bytes> m_keys;
    mfcndef::Request m_job;
    FlowNext m_sent; // last command
    ntag::Again m_again;
    std::string m_readerError; // text of the last error reply
    std::vector<Text> m_log;
    Text m_last;
};

} // namespace osc::openspool

#endif // OSC_OPENSPOOLFLOW_H
