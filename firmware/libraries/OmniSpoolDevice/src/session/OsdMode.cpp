#include "OsdMode.h"

#include "../data/OsdOpenPrintTag.h"

#include <OscProtocol.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace osd {

namespace {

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
    std::vector<osc::Text> explained(std::vector<osc::Text> reasons, const osc::taganalysis::Report &report,
                                     bool reset = false)
    {
        if (!m_saved || report.identity.uid != m_uid || !needsPassword(reasons, report, reset))
            return reasons;
        if (m_state != Passwords::State::Ok) {
            reasons.push_back(Passwords::text(m_state));
            return reasons;
        }
        if (!osc::writecheck::countsPasswords(report))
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
    osc::NoPasswordNames m_none;
    std::string m_uid; // of the tag they were asked for
    std::string m_chosen;
    Passwords::State m_state = Passwords::State::Ok;
};

bool isUnknown(const osc::Text &reason)
{
    return reason.meaning() == osc::Text::Meaning::PasswordUnknown;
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
    osc::Text caution() const override { return m_caution; }
    osc::Text keepHint() const override
    {
        return osc::gate::keepTagHint(m_flow.plan().strategy != osc::tagreset::Strategy::Type5);
    }
    ~ResetMode() override { wipe(); }
    bool start(osc::Text *) override
    {
        m_passwords.start();
        m_flow.start(m_expected);
        m_caution = {};
        return true;
    }
    std::vector<osc::Bytes> passwords(const std::string &uid) override { return m_passwords.forTag(uid, {}); }
    void takeAnyTag() override { m_expected.clear(); }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        // The analysis asks for none on NFC-V tags
        if (report.family == osc::taganalysis::Family::Type5)
            m_passwords.has(report.identity.uid, {});
        return m_passwords.explained(m_flow.check(report), report, true);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return closed(m_flow.refused(code, message));
    }
    osc::FlowNext cleared() override { return closed(m_flow.cleared()); }
    osc::FlowNext answered(bool yes) override { return closed(m_flow.answered(yes)); }
    osc::FlowNext reply(const osc::Reply &reply) override { return closed(m_flow.reply(reply)); }
    osc::FlowNext notSent() override { return closed(m_flow.notSent()); }
    osc::FlowNext noAnswer() override { return closed(m_flow.noAnswer()); }
    osc::FlowNext fetch(const std::string &name) override { return closed(m_passwords.fetch(name, &m_flow)); }
    osc::JobNext startJob() override { return m_job.start(m_flow.plan()); }
    osc::JobNext jobReply(const osc::Reply &reply) override { return m_job.reply(reply); }
    osc::JobNext jobNotSent() override { return m_job.notSent(); }
    osc::JobNext jobNoAnswer() override { return m_job.noAnswer(); }
    osc::FlowNext jobEnded(const osc::JobNext &end) override
    {
        return closed(m_flow.ended(end.kind == osc::JobNext::Kind::Finished, end.error));
    }

private:
    osc::FlowNext closed(osc::FlowNext next)
    {
        if (hasEnded(next)) {
            m_passwords.close();
            wipe();
        }
        // What the tag kept
        if (next.kind == osc::FlowNext::Kind::Finished && !next.log.empty())
            m_caution = osc::joined(next.log);
        return next;
    }
    void wipe()
    {
        m_flow.wipePasswords();
        m_job.wipePasswords();
    }

    std::string m_expected;
    osc::Text m_caution;
    OpenPasswords m_passwords;
    osc::tagreset::Flow m_flow{m_passwords.names()};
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
        m_notes = {};
        const std::string name = m_passwords.start(m_passwordName, error);
        if (error->isEmpty() && m_flow.start({m_data, m_protection, name, false}, error))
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
        const osc::Bytes message = osc::openspool::toNdefMessage(m_data);
        // Always first: the flow remembers the tag
        const std::vector<osc::Text> reasons = m_flow.check(report);
        return m_passwords.explained(
            reasons.empty() ? openSpoolReasons(report, message, m_protection) : reasons, report);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return noted(m_flow.refused(code, message));
    }
    osc::FlowNext cleared() override
    {
        osc::FlowNext next = noted(m_flow.cleared());
        if (next.question.id == "lock-permanent") {
            next.question.acceptText = OSC_TR("OsdMode", "Write and lock");
            next.question.checkText = OSC_TR("OsdMode", "I know that this tag can never be changed again.");
        }
        return next;
    }
    osc::FlowNext answered(bool yes) override { return noted(m_flow.answered(yes)); }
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
    osc::Text m_notes;
    std::string m_passwordName; // empty: none chosen
    OpenPasswords m_passwords;
    osc::openspool::WriteFlow m_flow{m_passwords.names()};
    osc::mfcndef::Job m_job;
    bool m_started = false;
};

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
        m_request.newInstanceUuid = randomUuid(m_random(16));
        const std::string name = m_passwords.start(m_passwordName, error);
        if (error->isEmpty() && m_flow.start(m_request, name, error))
            return true;
        m_passwords.close();
        return false;
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        // Always first: the flow remembers the tag
        const std::vector<osc::Text> reasons = m_flow.check(report);
        const bool known = osc::writecheck::passwordUnknown(report)
                           && m_passwords.has(report.identity.uid, m_passwordName);
        return m_passwords.explained(
            reasons.empty() ? openPrintTagReasons(report, m_request, known) : reasons, report);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return worded(m_flow.refused(code, message));
    }
    osc::FlowNext cleared() override
    {
        osc::FlowNext next = m_flow.cleared();
        return worded(std::move(next));
    }
    osc::FlowNext answered(bool yes) override { return worded(m_flow.answered(yes)); }
    osc::FlowNext reply(const osc::Reply &reply) override { return worded(m_flow.reply(reply)); }
    osc::FlowNext notSent() override { return worded(m_flow.notSent()); }
    osc::FlowNext noAnswer() override { return worded(m_flow.noAnswer()); }
    osc::FlowNext fetch(const std::string &name) override { return worded(m_passwords.fetch(name, &m_flow)); }

private:
    // Lock question: tick box; result: password
    osc::FlowNext worded(osc::FlowNext next)
    {
        if (next.kind == osc::FlowNext::Kind::Ask && next.question.id == "lock-permanent") {
            next.question.acceptText = OSC_TR("OsdMode", "Write and lock");
            next.question.checkText = OSC_TR("OsdMode", "I know that this data can never be changed again.");
        }
        if (next.kind == osc::FlowNext::Kind::Finished) {
            const auto add = [&next](const osc::Text &line) {
                next.message = osc::Text("", "%1\n%2").arg(next.message).arg(line);
            };
            if (!m_passwordName.empty())
                add(OSC_TR("OpenPrintTagWrite", "Tag protected with password \"%1\" (saved).").arg(m_passwordName));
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
    std::string m_passwordName; // empty: none chosen
    OpenPasswords m_passwords;
    osc::opt::WriteFlow m_flow{&openprinttag::shipped(), m_passwords.names()};
};

class TigerTagMode : public Mode
{
public:
    TigerTagMode(osc::tiger::Data data, Subject subject, Passwords *passwords)
        : m_data(std::move(data)), m_subject(std::move(subject)), m_passwords(passwords)
    {
        // No clock: without a date only "tag 1 of 1"
        // keeps readers from pairing two spools
        if (m_data.timestamp == 0)
            m_data.tagIndex = 0x11;
    }

    osc::Text title() const override { return OSC_TR("OsdMode", "Write"); }
    osc::Text subtitle() const override { return gateName(); }
    osc::Text gateName() const override { return osc::Text("", "TigerTag"); }
    Subject subject() const override { return m_subject; }
    bool repeats() const override { return true; }

    bool start(osc::Text *error) override
    {
        m_passwords.start();
        return m_flow.start(m_data, error);
    }
    // Is a reset possible first?
    std::vector<osc::Bytes> passwords(const std::string &uid) override { return m_passwords.forTag(uid, {}); }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        std::vector<osc::Text> reasons = m_flow.check(report);
        // No password helps against the others
        if (std::any_of(reasons.begin(), reasons.end(), isUnknown))
            reasons = m_passwords.explained(std::move(reasons), report);
        m_passwords.close();
        return reasons;
    }
    // Also if the tag could not be read
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        m_passwords.close();
        return m_flow.refused(code, message);
    }
    osc::FlowNext cleared() override { return m_flow.cleared(); }
    osc::FlowNext answered(bool yes) override { return m_flow.answered(yes); }
    osc::FlowNext reply(const osc::Reply &reply) override { return m_flow.reply(reply); }
    osc::FlowNext notSent() override { return m_flow.notSent(); }
    osc::FlowNext noAnswer() override { return m_flow.noAnswer(); }

private:
    osc::tiger::Data m_data;
    Subject m_subject;
    OpenPasswords m_passwords;
    osc::tigertag::WriteFlow m_flow;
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
        m_keep = Keep::Save;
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
        const osc::bambu::Found found = m_dumps->find(m_dump.uid, &stored);
        m_keep = osc::bambu::keep(found, stored, m_dump);
        if (m_keep == Keep::Differs)
            return {osc::bambu::keepText(m_keep, m_dump.uid)};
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
        if (m_keep == Keep::Stored)
            return ended(osc::bambu::keepText(m_keep, m_dump.uid), {});
        osc::Text noCard;
        if (m_keep == Keep::Unusable && !start(&noCard)) // pulled out meanwhile
            return ended(noCard, "save_failed");
        if (m_keep == Keep::Unusable)
            return ended(osc::bambu::keepText(m_keep, m_dump.uid), "save_failed");
        switch (m_dumps->save(m_dump, m_keep == Keep::Replace)) {
        case Storage::Written::Ok:
            return ended(OSC_TR("OsdMode", "Saved under \"Own scans\"."), {});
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
    using Keep = osc::bambu::Keep;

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
    Keep m_keep = Keep::Save;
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

bool needsPassword(const std::vector<osc::Text> &reasons, const osc::taganalysis::Report &report, bool reset)
{
    // Protected NFC-V tags may be locked, too
    return !reasons.empty()
           && (osc::writecheck::passwordUnknown(report)
               || (reset && osc::writecheck::directoryPasswordUnknown(report)))
           && (report.family != osc::taganalysis::Family::Type5
               || std::any_of(reasons.begin(), reasons.end(), isUnknown));
}

void replaceUnknown(std::vector<osc::Text> *reasons, const osc::Text &text)
{
    reasons->erase(std::remove_if(reasons->begin(), reasons->end(), isUnknown), reasons->end());
    reasons->push_back(text);
}

std::vector<osc::Text> openSpoolReasons(const osc::taganalysis::Report &report, const osc::Bytes &ndefMessage,
                                        osc::TagProtection protection, bool passwordTried)
{
    std::vector<osc::Text> reasons = osc::writecheck::openSpool(report, ndefMessage, protection);
    if (reasons.empty() && passwordTried && osc::writecheck::passwordUnknown(report))
        reasons.push_back(osc::writecheck::unknownPassword());
    return reasons;
}

Subject subjectOf(const osc::bambu::Dump &dump)
{
    std::string color = osc::openspool::normalizeHex(dump.colorRgba());
    if (color.size() == 8 && color.compare(6, 2, "00") == 0)
        color.clear(); // transparent filament
    return {dump.filamentName().empty() ? dump.material() : dump.filamentName(), std::move(color)};
}

std::shared_ptr<Mode> tigerTagMode(osc::tiger::Data data, Subject subject, Passwords *passwords)
{
    return std::make_shared<TigerTagMode>(std::move(data), std::move(subject), passwords);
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
    std::vector<osc::Text> reasons = osc::writecheck::openPrintTag(openprinttag::shipped(), report, request);
    if (reasons.empty() && !passwordSaved && osc::writecheck::passwordUnknown(report))
        reasons.push_back(osc::writecheck::unknownPassword());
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
