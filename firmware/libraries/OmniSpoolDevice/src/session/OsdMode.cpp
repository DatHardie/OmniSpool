#include "OsdMode.h"

#include "../data/OsdOpenPrintTag.h"

#include <OscProtocol.h>

#include <algorithm>
#include <cstring>
#include <optional>
#include <utility>

namespace osd {

namespace {

// Without saved passwords
class NoPasswords : public osc::PasswordNames
{
public:
    bool contains(const std::string &) const override { return false; }
    std::string forUid(const std::string &) const override { return {}; }
    void setForUid(const std::string &, const std::string &) override {}
    std::vector<std::string> pendingForUid(const std::string &) const override { return {}; }
    bool addPendingForUid(const std::string &, const std::string &) override { return true; }
    void clearUid(const std::string &) override {}
};

// The saved passwords during one process
class OpenPasswords
{
public:
    explicit OpenPasswords(Passwords *saved) : m_saved(saved) {}
    ~OpenPasswords() { close(); }
    OpenPasswords(const OpenPasswords &) = delete;
    OpenPasswords &operator=(const OpenPasswords &) = delete;

    osc::PasswordNames *names() { return m_saved ? static_cast<osc::PasswordNames *>(m_saved) : &m_none; }
    Passwords *saved() const { return m_saved; }
    Passwords::State open()
    {
        if (m_saved && !m_saved->isOpen())
            m_state = m_saved->open();
        return m_state;
    }
    void close()
    {
        if (m_saved)
            m_saved->close();
    }
    // Also after a tag that asked for none
    void start() { m_uid.clear(); }
    // The chosen one, empty if not saved
    // error: why they do not open
    std::string start(const std::string &chosen, osc::Text *error)
    {
        start();
        if (chosen.empty())
            return {};
        *error = Passwords::text(open());
        // Only saved ones: the device shows no digits
        return error->isEmpty() && names()->contains(chosen) ? chosen : std::string();
    }
    std::vector<osc::Bytes> forTag(const std::string &uid, const std::string &chosen)
    {
        m_uid = uid;
        m_chosen = chosen;
        return m_saved && open() == Passwords::State::Ok ? m_saved->forTag(uid, chosen) : std::vector<osc::Bytes>();
    }
    // For tags on which the analysis tries none
    bool has(const std::string &uid, const std::string &chosen)
    {
        std::vector<osc::Bytes> found = forTag(uid, chosen);
        for (osc::Bytes &password : found)
            osc::wipe(&password);
        return !found.empty();
    }
    template <typename Flow>
    osc::FlowNext fetch(const std::string &name, Flow *flow)
    {
        const Passwords::Entry *entry = m_saved ? m_saved->entry(name) : nullptr;
        return entry ? flow->fetched(entry->password.pwd, entry->password.pack)
                     : flow->notFetched(OSC_TR("OsdMode", "This password is not saved in the device."));
    }
    osc::Text exportHint(const std::string &name) const
    {
        const Passwords::Entry *entry = m_saved ? m_saved->entry(name) : nullptr;
        if (!entry || entry->backedUp)
            return {};
        return OSC_TR("OsdMode", "Only this device has the password “%1”. Export it in the settings.").arg(name);
    }
    // Why none of the saved ones fits
    std::vector<osc::Text> explained(std::vector<osc::Text> reasons, const osc::taganalysis::Report &report)
    {
        if (!m_saved || reasons.empty() || report.identity.uid != m_uid || !passwordUnknown(report))
            return reasons;
        if (m_state != Passwords::State::Ok) {
            reasons.push_back(Passwords::text(m_state));
            return reasons;
        }
        if (!countsPasswords(report))
            return reasons;
        std::string next; // only one was tried
        const std::string name = m_saved->refusedFirst(m_uid, m_chosen, &next);
        if (name.empty())
            return reasons;
        osc::Text text = OSC_TR("OsdMode", "The tag refused the saved password “%1”. It counts wrong passwords and "
                                           "locks itself for good after too many of them.").arg(name);
        if (!next.empty())
            text = osc::Text("", "%1 %2").arg(text).arg(OSC_TR("OsdMode", "The next try uses “%1”.").arg(next));
        replaceUnknown(&reasons, text);
        return reasons;
    }

private:
    Passwords *m_saved;
    NoPasswords m_none;
    std::string m_uid; // of the tag they were asked for
    std::string m_chosen;
    Passwords::State m_state = Passwords::State::Ok;
};

osc::Text notKnown()
{
    return OSC_TR("tagreset", "A password protects the tag, and OmniSpool does not know it.");
}

bool hasEnded(const osc::FlowNext &next)
{
    return next.kind == osc::FlowNext::Kind::Finished || next.kind == osc::FlowNext::Kind::Failed;
}

class ResetMode : public Mode
{
public:
    ResetMode(std::string expectedUid, Passwords *passwords)
        : m_expected(std::move(expectedUid)), m_passwords(passwords)
    {
    }

    osc::Text title() const override { return OSC_TR("OsdMode", "Reset tag"); }
    osc::Text gateName() const override { return osc::tagreset::Flow::mode(); }
    ~ResetMode() override { wipe(); }
    bool start(osc::Text *) override
    {
        m_passwords.start();
        m_flow.start(m_expected);
        return true;
    }
    std::vector<osc::Bytes> passwords(const std::string &uid) override { return m_passwords.forTag(uid, {}); }
    void takeAnyTag() override { m_expected.clear(); }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        m_uid = report.identity.uid;
        return m_passwords.explained(m_flow.check(report), report);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return closed(m_flow.refused(code, message));
    }
    osc::FlowNext cleared() override { return closed(m_flow.cleared()); }
    osc::FlowNext answered(bool yes) override { return closed(m_flow.answered(yes)); }
    osc::JobNext startJob() override { return m_job.start(m_flow.plan()); }
    osc::JobNext jobReply(const osc::Reply &reply) override { return m_job.reply(reply); }
    osc::JobNext jobNotSent() override { return m_job.notSent(); }
    osc::JobNext jobNoAnswer() override { return m_job.noAnswer(); }
    osc::FlowNext jobEnded(const osc::JobNext &end) override
    {
        const osc::FlowNext next = m_flow.ended(end.kind == osc::JobNext::Kind::Finished, end.error);
        if (next.kind == osc::FlowNext::Kind::Finished)
            m_passwords.names()->clearUid(m_uid);
        return closed(next);
    }

private:
    osc::FlowNext closed(osc::FlowNext next)
    {
        if (hasEnded(next)) {
            m_passwords.close();
            wipe();
        }
        return next;
    }
    void wipe()
    {
        m_flow.wipePasswords();
        m_job.wipePasswords();
    }

    std::string m_expected;
    std::string m_uid;
    OpenPasswords m_passwords;
    osc::tagreset::Flow m_flow;
    osc::tagreset::Job m_job;
};

class OpenSpoolMode : public Mode
{
public:
    OpenSpoolMode(osc::openspool::Data data, osc::TagProtection protection, Passwords *passwords,
                  std::string passwordName)
        : m_data(std::move(data)), m_protection(protection), m_passwords(passwords)
    {
        if (protection == osc::TagProtection::Password)
            m_passwordName = std::move(passwordName);
    }
    ~OpenSpoolMode() override { wipe(); }

    osc::Text title() const override { return OSC_TR("OsdMode", "Write"); }
    osc::Text subtitle() const override { return gateName(); }
    osc::Text gateName() const override { return osc::Text("", "OpenSpool"); }
    Subject subject() const override
    {
        std::string text = m_data.brand + ' ' + (m_data.material.empty() ? m_data.type : m_data.material);
        if (!m_data.colorName.empty())
            text += " \xC2\xB7 " + m_data.colorName;
        return {std::move(text), m_data.colorHex};
    }
    bool repeats() const override { return true; }

    bool start(osc::Text *error) override
    {
        const std::vector<osc::Text> errors = osc::openspool::validate(m_data);
        if (!errors.empty()) {
            *error = errors.front();
            return false;
        }
        m_message = osc::openspool::toNdefMessage(m_data);
        m_held.reset();
        m_notes = {};
        const std::string name = m_passwords.start(m_passwordName, error);
        if (error->isEmpty() && m_flow.start({m_message, m_protection, name, false}, error))
            return true;
        m_passwords.close();
        return false;
    }
    std::vector<osc::Bytes> passwords(const std::string &uid) override
    {
        return m_passwords.forTag(uid, m_passwordName);
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        m_newCc = report.family == osc::taganalysis::Family::Ntag
                  && osc::ntag::planWrite(report.ntag, m_message).startPage == 3;
        m_removed = m_protection == osc::TagProtection::None && m_passwords.saved()
            ? m_passwords.saved()->nameFor(report.identity.uid, passwordOf(report))
            : std::string();
        // Always first: the flow remembers the tag
        const std::vector<osc::Text> reasons = m_flow.check(report);
        return m_passwords.explained(
            reasons.empty() ? openSpoolReasons(report, m_message, m_protection) : reasons, report);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return noted(m_flow.refused(code, message));
    }
    osc::FlowNext cleared() override
    {
        const osc::Text cc = OSC_TR("OsdMode", "This tag has no NDEF format yet. Writing gives it one (capability "
                                               "container, one-time programmable); this cannot be undone.");
        osc::FlowNext next = noted(m_flow.cleared());
        osc::Question &q = next.question;
        if (next.kind == osc::FlowNext::Kind::Ask) {
            if (m_newCc)
                q.text = osc::Text("", "%1\n\n%2").arg(q.text).arg(cc);
            q.acceptText = OSC_TR("OsdMode", "Write and lock");
            q.checkText = OSC_TR("OsdMode", "I know that this tag can never be changed again.");
        } else if (m_newCc) {
            m_held = std::move(next);
            next = {};
            next.kind = osc::FlowNext::Kind::Ask;
            q.id = "ntag-cc";
            q.kind = osc::Question::Kind::Warning;
            q.title = OSC_TR("OsdMode", "Format tag");
            q.text = cc;
            q.acceptText = OSC_TR("OpenSpoolTab", "Write tag");
            q.checkText = OSC_TR("OsdMode", "I know that this cannot be undone.");
        }
        if (!m_removed.empty()) {
            const osc::Text text = OSC_TR("OsdMode", "The password “%1” protects this tag. Write protection is set to "
                                                     "none: writing removes the password, then anyone can change the "
                                                     "tag.").arg(m_removed);
            if (m_held) {
                q.text = osc::Text("", "%1\n\n%2").arg(text).arg(q.text);
                return next;
            }
            m_held = std::move(next);
            next = {};
            next.kind = osc::FlowNext::Kind::Ask;
            next.question = {"protection-remove", osc::Question::Kind::Warning, OSC_TR("OsdMode", "Remove password?"),
                             text, OSC_TR("OpenSpoolTab", "Write tag"), {}};
        }
        return next;
    }
    osc::FlowNext answered(bool yes) override
    {
        if (!m_held)
            return noted(m_flow.answered(yes));
        osc::FlowNext next = std::move(*m_held);
        m_held.reset();
        if (!yes) {
            next = {};
            next.code = "declined";
            next.message = OSC_TR("OpenSpoolWrite", "Cancelled.");
        }
        return noted(std::move(next));
    }
    osc::FlowNext reply(const osc::Reply &reply) override { return noted(m_flow.reply(reply)); }
    osc::FlowNext notSent() override { return noted(m_flow.notSent()); }
    osc::FlowNext noAnswer() override { return noted(m_flow.noAnswer()); }
    osc::FlowNext fetch(const std::string &name) override
    {
        return noted(m_passwords.fetch(name, &m_flow));
    }

    osc::JobNext startJob() override
    {
        const osc::JobNext next = m_job.start(m_flow.request());
        m_started = next.kind != osc::JobNext::Kind::Failed;
        return next;
    }
    osc::JobNext jobReply(const osc::Reply &reply) override { return m_job.reply(reply); }
    osc::JobNext jobNotSent() override { return m_job.notSent(); }
    osc::JobNext jobNoAnswer() override { return m_job.noAnswer(); }
    osc::FlowNext jobEnded(const osc::JobNext &end) override
    {
        return noted(m_started ? m_flow.ended(m_job.outcome()) : m_flow.notStarted(end.error));
    }

private:
    // Verified by the analysis, else empty
    static osc::Bytes passwordOf(const osc::taganalysis::Report &report)
    {
        if (report.family == osc::taganalysis::Family::Ntag)
            return report.ntag.isPasswordProtected() ? report.ntagPassword : osc::Bytes();
        for (const osc::taganalysis::Sector &s : report.sectors) {
            if (s.kind == osc::taganalysis::SectorKind::Ndef && s.keyB.source == osc::tagkeys::Source::Password)
                return s.keyB.key;
        }
        return {};
    }
    void note(const osc::Text &line)
    {
        m_notes = m_notes.isEmpty() ? line : osc::Text("", "%1\n%2").arg(m_notes).arg(line);
    }
    // The result shows all lines of the flow
    osc::FlowNext noted(osc::FlowNext next)
    {
        for (const osc::Text &line : next.log) {
            if (std::strcmp(line.context(), "OpenSpoolWrite") == 0)
                note(line);
        }
        if (!hasEnded(next))
            return next;
        const Passwords *saved = m_passwords.saved();
        if (next.kind == osc::FlowNext::Kind::Finished) {
            const osc::Text hint = m_passwords.exportHint(m_passwordName);
            if (!hint.isEmpty())
                note(hint);
            next.message = m_notes;
        } else if (next.code == "save_failed" && saved) {
            next.message = osc::Text("", "%1\n%2").arg(next.message).arg(Passwords::text(saved->last()));
        }
        m_passwords.close();
        wipe();
        return next;
    }
    void wipe()
    {
        m_flow.wipePasswords();
        m_job.wipeKeys();
    }

    osc::openspool::Data m_data;
    osc::TagProtection m_protection;
    osc::Bytes m_message;
    bool m_newCc = false;
    std::optional<osc::FlowNext> m_held; // until the question is answered
    osc::Text m_notes;
    std::string m_passwordName; // empty: none chosen
    std::string m_removed;      // password that writing removes
    OpenPasswords m_passwords;
    osc::openspool::WriteFlow m_flow{m_passwords.names()};
    osc::mfcndef::Job m_job;
    bool m_started = false;
};

// Goes on with a lock that stopped
bool finishesLock(const osc::taganalysis::Report &report, osc::opt::Request *request)
{
    const osc::opt::Spec &spec = openprinttag::shipped();
    if (request->protection != osc::TagProtection::Lock || report.type5.lockedBlocks().empty())
        return false;
    const osc::opt::Reading tag = osc::opt::read(spec, report);
    if (!tag.record.hasMain())
        return false;
    osc::opt::Request same = *request;
    same.newInstanceUuid.clear();
    const std::string uuid =
        osc::opt::textAt(*tag.data[static_cast<int>(osc::opt::Region::Main)], "instance_uuid");
    if (!uuid.empty())
        same.main["instance_uuid"] = osc::opt::textValue(uuid);
    osc::opt::Plan plan = osc::opt::plan(spec, report, same);
    // A printer may have written the aux region
    const auto beforeAux = [&plan](int block) { return block < plan.auxBlock; };
    if (std::any_of(plan.blocks.begin(), plan.blocks.end(), beforeAux))
        return false;
    same.clear = false;
    plan = osc::opt::plan(spec, report, same);
    const osc::type5::NxpInfo &nxp = report.type5.nxp;
    const bool locked = plan.lockBlocks.empty() && nxp.afiLocked() && nxp.dsfidLocked() && nxp.easLocked();
    if (!plan.blockers.empty() || !plan.blocks.empty() || locked)
        return false;
    *request = std::move(same);
    return true;
}

class OpenPrintTagMode : public Mode
{
public:
    OpenPrintTagMode(osc::opt::Request request, Random random, Passwords *passwords, std::string passwordName)
        : m_request(std::move(request)), m_random(std::move(random)), m_passwords(passwords)
    {
        if (m_request.protection == osc::TagProtection::Password)
            m_passwordName = std::move(passwordName);
    }
    ~OpenPrintTagMode() override { m_flow.wipePasswords(); }

    osc::Text title() const override { return OSC_TR("OsdMode", "Write"); }
    osc::Text subtitle() const override { return gateName(); }
    osc::Text gateName() const override { return osc::Text("", "OpenPrintTag"); }
    osc::Text keepHint() const override
    {
        return OSC_TR("OpenPrintTagWrite", "Keep the tag on the reader until writing is done.");
    }
    Subject subject() const override
    {
        const auto value = [this](const char *field) {
            return osc::opt::textAt(m_request.main, field);
        };
        std::string text;
        for (const char *field : {"brand_name", "material_type"}) {
            const std::string part = value(field);
            if (!part.empty())
                text += (text.empty() ? "" : " ") + part;
        }
        const std::string name = value("material_name");
        if (!name.empty())
            text += (text.empty() ? "" : " \xC2\xB7 ") + name;
        return {std::move(text), osc::openspool::normalizeHex(value("primary_color"))};
    }
    bool repeats() const override { return true; }

    bool start(osc::Text *error) override
    {
        m_held.reset();
        m_replaces = m_finishes = m_removes = false;
        m_request.newInstanceUuid = randomUuid(m_random(16));
        const std::string name = m_passwords.start(m_passwordName, error);
        if (error->isEmpty() && m_flow.start(m_request, name, error))
            return true;
        m_passwords.close();
        return false;
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        m_uid = report.identity.uid;
        osc::opt::Request request = m_request;
        osc::Text error;
        m_finishes = finishesLock(report, &request) && m_flow.start(request, {}, &error);
        // The flow goes by the record
        const osc::opt::Record record = osc::opt::read(openprinttag::shipped(), report).record;
        m_replaces = !m_finishes
                     && (report.content == osc::taganalysis::Content::OpenPrintTag || record.hasMain());
        m_others = record.preceding > 0;
        m_uri = shortened(record.uri);
        // Always first: the flow remembers the tag
        const std::vector<osc::Text> reasons = m_flow.check(report);
        const bool isProtected = passwordUnknown(report);
        const bool known = isProtected && m_passwords.has(m_uid, m_passwordName);
        m_removes = isProtected && m_request.protection == osc::TagProtection::None;
        return m_passwords.explained(
            reasons.empty() ? openPrintTagReasons(report, m_request, known) : reasons, report);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return worded(m_flow.refused(code, message));
    }
    osc::FlowNext cleared() override
    {
        osc::FlowNext next = asksToReplace(m_flow.cleared());
        if (!m_removes)
            return next;
        // The flow tries the saved ones later
        const osc::Text text = OSC_TR("OsdMode", "A password protects this tag. Write protection is set to none: "
                                                 "writing removes the password, then anyone can change the tag.");
        if (next.kind == osc::FlowNext::Kind::Ask) {
            next.question.text = osc::Text("", "%1\n\n%2").arg(text).arg(next.question.text);
            return next;
        }
        m_held = std::move(next);
        next = {};
        next.kind = osc::FlowNext::Kind::Ask;
        next.question = {"protection-remove", osc::Question::Kind::Warning, OSC_TR("OsdMode", "Remove password?"),
                         text, OSC_TR("OpenSpoolTab", "Write tag"), {}};
        return next;
    }
    osc::FlowNext answered(bool yes) override
    {
        if (!m_held)
            return worded(m_flow.answered(yes));
        osc::FlowNext next = std::move(*m_held);
        m_held.reset();
        if (yes)
            return worded(std::move(next));
        next = {};
        next.code = "declined";
        next.message = OSC_TR("OpenPrintTagWrite", "Cancelled; nothing written.");
        return worded(std::move(next));
    }
    osc::FlowNext reply(const osc::Reply &reply) override { return worded(m_flow.reply(reply)); }
    osc::FlowNext notSent() override { return worded(m_flow.notSent()); }
    osc::FlowNext noAnswer() override { return worded(m_flow.noAnswer()); }
    osc::FlowNext fetch(const std::string &name) override { return worded(m_passwords.fetch(name, &m_flow)); }

private:
    osc::FlowNext asksToReplace(osc::FlowNext next)
    {
        m_known = m_flow.result().warnings.size();
        const bool sameLayout = next.question.id != "openprinttag-overwrite";
        m_others = m_others && sameLayout; // else they go
        if (!m_replaces || !sameLayout)
            return worded(std::move(next));
        // The flow replaces its own data unasked
        m_held = std::move(next);
        next = {};
        next.kind = osc::FlowNext::Kind::Ask;
        next.question = {"openprinttag-replace", osc::Question::Kind::Warning, OSC_TR("OsdMode", "Replace data"),
                         OSC_TR("OsdMode", "Tag %1 already holds OpenPrintTag data. Writing replaces all of it, "
                                           "also fields that this device does not show. Continue?").arg(m_uid),
                         OSC_TR("OsdMode", "Replace"), {}};
        if (m_others)
            next.question.text = withOthers(OSC_TR("OsdMode", "In front of the OpenPrintTag data the tag holds other "
                                                              "data; it stays."), next.question.text);
        return next;
    }
    // At most 100 bytes, whole characters
    static std::string shortened(std::string text)
    {
        size_t end = 100;
        if (text.size() <= end)
            return text;
        while (end > 0 && (text[end] & 0xC0) == 0x80)
            --end;
        return text.substr(0, end) + "...";
    }
    osc::Text withOthers(const osc::Text &others, const osc::Text &question) const
    {
        const osc::Text named = m_uri.empty() ? others : osc::Text("", "%1\n%2").arg(others).arg(m_uri);
        return osc::Text("", "%1\n\n%2").arg(named).arg(question);
    }
    // Lock question: tick box; result: new warnings
    osc::FlowNext worded(osc::FlowNext next)
    {
        if (next.kind == osc::FlowNext::Kind::Ask && next.question.id == "lock-permanent") {
            next.question.acceptText = OSC_TR("OsdMode", "Write and lock");
            next.question.checkText = OSC_TR("OsdMode", "I know that this data can never be changed again.");
            if (m_others)
                next.question.text = withOthers(OSC_TR("OsdMode", "In front of the OpenPrintTag data the tag holds "
                                                                  "other data; it stays and is locked too."),
                                                next.question.text);
        }
        if (next.kind == osc::FlowNext::Kind::Finished) {
            if (m_finishes) // nothing written
                next.message = OSC_TR("OsdMode", "The data of tag %1 is now locked permanently.").arg(m_uid);
            const auto add = [&next](const osc::Text &line) {
                next.message = osc::Text("", "%1\n%2").arg(next.message).arg(line);
            };
            if (!m_passwordName.empty())
                add(OSC_TR("OpenPrintTagWrite", "Tag protected with password \"%1\" (saved).").arg(m_passwordName));
            const std::vector<osc::Text> &warnings = m_flow.result().warnings;
            for (size_t i = m_known; i < warnings.size(); ++i)
                add(warnings[i]);
            const osc::Text hint = m_passwords.exportHint(m_passwordName);
            if (!hint.isEmpty())
                add(hint);
        }
        if (next.code == "save_failed" && m_passwords.saved())
            next.message = osc::Text("", "%1\n%2").arg(next.message).arg(Passwords::text(m_passwords.saved()->last()));
        if (hasEnded(next)) {
            m_passwords.close();
            m_flow.wipePasswords();
        }
        return next;
    }

    osc::opt::Request m_request;
    Random m_random;
    std::string m_uid;
    bool m_replaces = false;
    bool m_finishes = false; // only the lock is missing
    bool m_others = false;   // records in front of the data
    std::string m_uri;
    size_t m_known = 0; // warnings from before writing
    std::optional<osc::FlowNext> m_held; // until the question is answered
    std::string m_passwordName; // empty: none chosen
    bool m_removes = false;     // a password protects the tag
    OpenPasswords m_passwords;
    osc::opt::WriteFlow m_flow{&openprinttag::shipped(), m_passwords.names()};
};

// The analysis has read the whole tag
class BambuReadMode : public Mode
{
public:
    BambuReadMode(osc::HmacSha256 hmac, std::shared_ptr<const Dumps> dumps)
        : m_hmac(std::move(hmac)), m_dumps(std::move(dumps))
    {
    }

    osc::Text title() const override { return OSC_TR("BambuRead", "Read Bambu tag"); }
    osc::Text gateName() const override { return title(); }
    Subject subject() const override { return m_subject; }
    bool writes() const override { return false; }
    bool repeats() const override { return true; }

    bool start(osc::Text *error) override
    {
        *error = cardError(m_dumps->state());
        return error->isEmpty();
    }
    void takeAnyTag() override { m_subject = {}; }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        using osc::taganalysis::Sector;
        m_subject = {};
        m_unread.clear();
        m_found = Dumps::Found::None;
        if (report.identity.classicBlocks() != 64)
            return {OSC_TR("tagid", "Bambu Lab tags are MIFARE Classic 1K")};
        bool some = false;
        for (const Sector &s : report.sectors) {
            some = some || s.kind == osc::taganalysis::SectorKind::Bambu;
            if (s.blocks.empty())
                m_unread.push_back(s.index);
        }
        if (some && !m_unread.empty())
            return {}; // a read error, no other tag
        if (report.content != osc::taganalysis::Content::Bambu)
            return {OSC_TR("tagid", "only genuine Bambu Lab tags (keys derived from the UID)")};
        m_dump = osc::taganalysis::bambuDump(report);
        m_dump.addDerivedKeys(m_hmac);
        m_subject = subjectOf(m_dump);
        osc::bambu::Dump stored;
        m_found = m_dumps->find(m_dump.uid, &stored);
        if (m_found == Dumps::Found::Dump && !osc::bambu::Dump::sameClone(stored, m_dump))
            return {OSC_TR("BambuRead", "Warning: the tag differs from the stored dump %1; the "
                                        "stored file is kept.").arg(m_dump.uid)};
        return {};
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return ended(message, code);
    }
    osc::FlowNext cleared() override
    {
        if (!m_unread.empty())
            return ended(OSC_TR("OsdMode", "Sectors %1 could not be read; the dump was not saved.")
                             .arg(osc::taganalysis::sectorList(m_unread)),
                         SP_ERR_READ_FAILED);
        if (m_found == Dumps::Found::Dump)
            return ended(OSC_TR("OsdMode", "This tag is already stored; its file stays as it is."), {});
        osc::Text noCard;
        if (m_found == Dumps::Found::Kept && !start(&noCard)) // pulled out meanwhile
            return ended(noCard, "save_failed");
        if (m_found == Dumps::Found::Kept)
            return ended(OSC_TR("OsdMode", "The microSD card has a file for this tag that cannot be read or belongs "
                                           "to another tag. It stays; the dump was not saved."),
                         "save_failed");
        switch (m_dumps->save(m_dump, m_found == Dumps::Found::Broken)) {
        case Storage::Written::Ok:
            return ended(OSC_TR("BambuRead", "Dump saved: %1").arg(Dumps::scanPath(m_dump.uid)), {});
        case Storage::Written::Full:
            return ended(OSC_TR("OsdMode", "The microSD card is full; the dump was not saved."), "save_failed");
        case Storage::Written::Failed:
            break;
        }
        return ended(OSC_TR("BambuRead", "Dump could not be saved in %1.").arg(Dumps::ScanDir), "save_failed");
    }
    osc::FlowNext answered(bool) override { return {}; } // asks nothing
    std::string dumpUid() const override { return m_dump.uid; }

private:
    // code empty: done
    static osc::FlowNext ended(const osc::Text &message, const std::string &code)
    {
        osc::FlowNext next;
        next.kind = code.empty() ? osc::FlowNext::Kind::Finished : osc::FlowNext::Kind::Failed;
        next.code = code;
        next.message = message;
        return next;
    }

    osc::HmacSha256 m_hmac;
    std::shared_ptr<const Dumps> m_dumps;
    osc::bambu::Dump m_dump;
    Subject m_subject;
    std::vector<int> m_unread;
    Dumps::Found m_found = Dumps::Found::None;
};

} // namespace

std::shared_ptr<Mode> resetMode(std::string expectedUid, Passwords *passwords)
{
    return std::make_shared<ResetMode>(std::move(expectedUid), passwords);
}

std::shared_ptr<Mode> openSpoolMode(osc::openspool::Data data, osc::TagProtection protection, Passwords *passwords,
                                    std::string passwordName)
{
    return std::make_shared<OpenSpoolMode>(std::move(data), protection, passwords, std::move(passwordName));
}

bool passwordUnknown(const osc::taganalysis::Report &report)
{
    using osc::taganalysis::Sector;
    if (report.family == osc::taganalysis::Family::Ntag)
        return report.ntag.isPasswordProtected() && report.ntagPassword.empty();
    if (report.family == osc::taganalysis::Family::Type5)
        return report.type5.nxp.isProtected();
    // The job tries the transport key and the passwords
    return report.family == osc::taganalysis::Family::Classic
           && std::any_of(report.sectors.begin(), report.sectors.end(), [](const Sector &s) {
                  return s.kind == osc::taganalysis::SectorKind::Ndef && s.keyB.key != osc::mfc::transportKey()
                         && s.keyB.source != osc::tagkeys::Source::Password;
              });
}

bool countsPasswords(const osc::taganalysis::Report &report)
{
    return report.family == osc::taganalysis::Family::Ntag && (report.ntag.access & 0x07);
}

void replaceUnknown(std::vector<osc::Text> *reasons, const osc::Text &text)
{
    const std::string unknown = notKnown().render();
    reasons->erase(std::remove_if(reasons->begin(), reasons->end(),
                                  [&unknown](const osc::Text &reason) { return reason.render() == unknown; }),
                   reasons->end());
    reasons->push_back(text);
}

std::vector<osc::Text> openSpoolReasons(const osc::taganalysis::Report &report, const osc::Bytes &ndefMessage,
                                        osc::TagProtection protection, bool passwordTried)
{
    std::vector<osc::Text> reasons = osc::writecheck::openSpool(report, ndefMessage, protection);
    if (reasons.empty() && passwordTried && passwordUnknown(report))
        reasons.push_back(notKnown());
    return reasons;
}

Subject subjectOf(const osc::bambu::Dump &dump)
{
    std::string color = osc::openspool::normalizeHex(dump.colorRgba());
    if (color.size() == 8 && color.compare(6, 2, "00") == 0)
        color.clear(); // transparent filament
    return {dump.filamentName().empty() ? dump.material() : dump.filamentName(), std::move(color)};
}

std::shared_ptr<Mode> bambuReadMode(osc::HmacSha256 hmac, std::shared_ptr<const Dumps> dumps)
{
    return std::make_shared<BambuReadMode>(std::move(hmac), std::move(dumps));
}

std::shared_ptr<Mode> openPrintTagMode(osc::opt::Request request, Random random, Passwords *passwords,
                                       std::string passwordName)
{
    return std::make_shared<OpenPrintTagMode>(std::move(request), std::move(random), passwords,
                                              std::move(passwordName));
}

std::vector<osc::Text> openPrintTagReasons(const osc::taganalysis::Report &report, const osc::opt::Request &request,
                                           bool passwordSaved)
{
    osc::opt::Request same = request;
    finishesLock(report, &same);
    std::vector<osc::Text> reasons = osc::writecheck::openPrintTag(openprinttag::shipped(), report, same);
    if (reasons.empty() && !passwordSaved && passwordUnknown(report))
        reasons.push_back(notKnown());
    // Silent is not unprotected
    if (reasons.empty() && !report.type5.nxp.valid && osc::type5::isSlix2(osc::tagid::cleanUid(report.identity.uid)))
        reasons.push_back(OSC_TR("OsdMode", "The tag does not tell whether a password protects it."));
    return reasons;
}

std::string randomUuid(osc::Bytes random)
{
    random.resize(16);
    random[6] = static_cast<char>((random[6] & 0x0F) | 0x40);
    random[8] = static_cast<char>((random[8] & 0x3F) | 0x80);
    std::string text = osc::toHex(random);
    for (const size_t at : {20, 16, 12, 8})
        text.insert(at, 1, '-');
    return text;
}

} // namespace osd
