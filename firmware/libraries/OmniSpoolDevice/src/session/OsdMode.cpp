#include "OsdMode.h"

#include "../data/OsdOpenPrintTag.h"

#include <OscProtocol.h>

#include <algorithm>
#include <cstring>
#include <optional>
#include <utility>

namespace osd {

namespace {

class ResetMode : public Mode
{
public:
    explicit ResetMode(std::string expectedUid) : m_expected(std::move(expectedUid)) {}

    osc::Text title() const override { return OSC_TR("OsdMode", "Reset tag"); }
    osc::Text gateName() const override { return osc::tagreset::Flow::mode(); }
    bool start(osc::Text *) override
    {
        m_flow.start(m_expected);
        return true;
    }
    void takeAnyTag() override { m_expected.clear(); }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override { return m_flow.check(report); }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return m_flow.refused(code, message);
    }
    osc::FlowNext cleared() override { return m_flow.cleared(); }
    osc::FlowNext answered(bool yes) override { return m_flow.answered(yes); }
    osc::JobNext startJob() override { return m_job.start(m_flow.plan()); }
    osc::JobNext jobReply(const osc::Reply &reply) override { return m_job.reply(reply); }
    osc::JobNext jobNotSent() override { return m_job.notSent(); }
    osc::JobNext jobNoAnswer() override { return m_job.noAnswer(); }
    osc::FlowNext jobEnded(const osc::JobNext &end) override
    {
        return m_flow.ended(end.kind == osc::JobNext::Kind::Finished, end.error);
    }

private:
    std::string m_expected;
    osc::tagreset::Flow m_flow;
    osc::tagreset::Job m_job;
};

// This device saves no tag passwords yet
class NoPasswords : public osc::PasswordNames
{
public:
    bool contains(const std::string &) const override { return false; }
    std::string forUid(const std::string &) const override { return {}; }
    void setForUid(const std::string &, const std::string &) override {}
    std::string pendingForUid(const std::string &) const override { return {}; }
    void setPendingForUid(const std::string &, const std::string &) override {}
    void clearUid(const std::string &) override {}
};

// The job tries only the transport key
bool passwordUnknown(const osc::taganalysis::Report &report)
{
    using osc::taganalysis::Sector;
    if (report.family == osc::taganalysis::Family::Ntag)
        return report.ntag.isPasswordProtected();
    if (report.family == osc::taganalysis::Family::Type5)
        return report.type5.nxp.isProtected();
    return report.family == osc::taganalysis::Family::Classic
           && std::any_of(report.sectors.begin(), report.sectors.end(), [](const Sector &s) {
                  return s.kind == osc::taganalysis::SectorKind::Ndef && s.keyB.key != osc::mfc::transportKey();
              });
}

class OpenSpoolMode : public Mode
{
public:
    OpenSpoolMode(osc::openspool::Data data, osc::TagProtection protection)
        : m_data(std::move(data)), m_protection(protection)
    {
    }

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
        return m_flow.start({m_message, m_protection, {}, false}, error);
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        m_newCc = report.family == osc::taganalysis::Family::Ntag
                  && osc::ntag::planWrite(report.ntag, m_message).startPage == 3;
        // Always first: the flow remembers the tag
        const std::vector<osc::Text> reasons = m_flow.check(report);
        return reasons.empty() ? openSpoolReasons(report, m_message, m_protection) : reasons;
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return m_flow.refused(code, message);
    }
    osc::FlowNext cleared() override
    {
        const osc::Text cc = OSC_TR("OsdMode", "This tag has no NDEF format yet. Writing gives it one (capability "
                                               "container, one-time programmable); this cannot be undone.");
        osc::FlowNext next = m_flow.cleared();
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
        return next;
    }
    osc::FlowNext reply(const osc::Reply &reply) override { return noted(m_flow.reply(reply)); }
    osc::FlowNext notSent() override { return noted(m_flow.notSent()); }
    osc::FlowNext noAnswer() override { return noted(m_flow.noAnswer()); }
    osc::FlowNext notFetched(const osc::Text &error) override { return noted(m_flow.notFetched(error)); }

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
    // The result shows all lines of the flow
    osc::FlowNext noted(osc::FlowNext next)
    {
        for (const osc::Text &line : next.log) {
            if (std::strcmp(line.context(), "OpenSpoolWrite") == 0)
                m_notes = m_notes.isEmpty() ? line : osc::Text("", "%1\n%2").arg(m_notes).arg(line);
        }
        if (next.kind == osc::FlowNext::Kind::Finished)
            next.message = m_notes;
        return next;
    }

    osc::openspool::Data m_data;
    osc::TagProtection m_protection;
    osc::Bytes m_message;
    bool m_newCc = false;
    std::optional<osc::FlowNext> m_held; // until the question is answered
    osc::Text m_notes;
    NoPasswords m_names;
    osc::openspool::WriteFlow m_flow{&m_names};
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
    OpenPrintTagMode(osc::opt::Request request, Random random)
        : m_request(std::move(request)), m_random(std::move(random))
    {
    }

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
        m_replaces = m_finishes = false;
        m_request.newInstanceUuid = randomUuid(m_random(16));
        return m_flow.start(m_request, {}, error);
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
        return reasons.empty() ? openPrintTagReasons(report, m_request) : reasons;
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return m_flow.refused(code, message);
    }
    osc::FlowNext cleared() override
    {
        osc::FlowNext next = m_flow.cleared();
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
        return next;
    }
    osc::FlowNext reply(const osc::Reply &reply) override { return worded(m_flow.reply(reply)); }
    osc::FlowNext notSent() override { return worded(m_flow.notSent()); }
    osc::FlowNext noAnswer() override { return worded(m_flow.noAnswer()); }
    osc::FlowNext notFetched(const osc::Text &error) override { return worded(m_flow.notFetched(error)); }

private:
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
            const std::vector<osc::Text> &warnings = m_flow.result().warnings;
            for (size_t i = m_known; i < warnings.size(); ++i)
                next.message = osc::Text("", "%1\n%2").arg(next.message).arg(warnings[i]);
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
    NoPasswords m_names;
    osc::opt::WriteFlow m_flow{&openprinttag::shipped(), &m_names};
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
        switch (m_dumps->state()) {
        case Storage::State::Ready:
            return true;
        case Storage::State::NoCard:
            *error = OSC_TR("OsdMode", "No microSD card found. Insert a card formatted with FAT32.");
            return false;
        case Storage::State::NoFileSystem:
            break;
        }
        *error = OSC_TR("OsdMode", "The microSD card cannot be read. This device needs FAT32; cards over 32 GB "
                                   "come with exFAT.");
        return false;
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
        m_subject = {m_dump.filamentName().empty() ? m_dump.material() : m_dump.filamentName(),
                     osc::openspool::normalizeHex(m_dump.colorRgba())};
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

std::shared_ptr<Mode> resetMode(std::string expectedUid)
{
    return std::make_shared<ResetMode>(std::move(expectedUid));
}

std::shared_ptr<Mode> openSpoolMode(osc::openspool::Data data, osc::TagProtection protection)
{
    return std::make_shared<OpenSpoolMode>(std::move(data), protection);
}

std::vector<osc::Text> openSpoolReasons(const osc::taganalysis::Report &report, const osc::Bytes &ndefMessage,
                                        osc::TagProtection protection)
{
    std::vector<osc::Text> reasons = osc::writecheck::openSpool(report, ndefMessage, protection);
    if (reasons.empty() && passwordUnknown(report))
        reasons.push_back(OSC_TR("tagreset", "A password protects the tag, and OmniSpool does not know it."));
    return reasons;
}

std::shared_ptr<Mode> bambuReadMode(osc::HmacSha256 hmac, std::shared_ptr<const Dumps> dumps)
{
    return std::make_shared<BambuReadMode>(std::move(hmac), std::move(dumps));
}

std::shared_ptr<Mode> openPrintTagMode(osc::opt::Request request, Random random)
{
    return std::make_shared<OpenPrintTagMode>(std::move(request), std::move(random));
}

std::vector<osc::Text> openPrintTagReasons(const osc::taganalysis::Report &report, const osc::opt::Request &request)
{
    osc::opt::Request same = request;
    finishesLock(report, &same);
    std::vector<osc::Text> reasons = osc::writecheck::openPrintTag(openprinttag::shipped(), report, same);
    if (reasons.empty() && passwordUnknown(report))
        reasons.push_back(OSC_TR("tagreset", "A password protects the tag, and OmniSpool does not know it."));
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
