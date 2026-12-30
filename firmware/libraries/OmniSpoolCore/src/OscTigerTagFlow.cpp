#include "OscTigerTagFlow.h"
#include "OscGate.h"
#include "OscProtocol.h"
#include "OscWriteCheck.h"

#include <utility>

namespace osc::tigertag {

using taganalysis::Content;

std::vector<Text> inputErrors(const tiger::Data &d)
{
    std::vector<Text> out;
    if (d.kind != tiger::Kind::Standard && d.kind != tiger::Kind::Plus)
        out.push_back(OSC_TR("TigerTagWrite", "Only TigerTag and TigerTag+ can be written."));
    if (d.kind == tiger::Kind::Plus && (d.product == 0 || d.product == tiger::NoProduct))
        out.push_back(OSC_TR("TigerTagWrite", "Choose a product."));
    if (d.type != tiger::TypeFilament)
        out.push_back(OSC_TR("TigerTagWrite", "OmniSpool writes filament only."));
    if (d.material == 0)
        out.push_back(OSC_TR("TigerTagWrite", "Choose a material."));
    if (!*tiger::diameterMm(d.diameter))
        out.push_back(OSC_TR("TigerTagWrite", "Choose a diameter."));
    const auto above = [](int min, int max) { return max != 0 && min > max; }; // 0: not given
    if (above(d.nozzleMin, d.nozzleMax) || above(d.bedMin, d.bedMax))
        out.push_back(OSC_TR("TigerTagWrite", "The lowest temperature is above the highest."));
    if (d.measure > tiger::MaxMeasure || d.available > tiger::MaxMeasure)
        out.push_back(OSC_TR("TigerTagWrite", "The weight is too large."));
    if (d.td != 0 && (d.td < tiger::TdMin || d.td > tiger::TdMax))
        out.push_back(OSC_TR("TigerTagWrite", "The TD must be between %1 and %2.")
                          .arg(tiger::TdMin / 10)
                          .arg(tiger::TdMax / 10));
    if (d.message.size() > tiger::MessageBytes)
        out.push_back(OSC_TR("TigerTagWrite", "The message is too long."));
    if (d.available > d.measure)
        out.push_back(OSC_TR("TigerTagWrite", "More is left than the spool weighs."));
    return out;
}

#if OSC_FEATURE_READ_FLOWS
Reading read(const taganalysis::Report &report)
{
    if (report.family != taganalysis::Family::Ntag && report.type2.empty())
        return {SP_ERR_WRONG_TAG, OSC_TR("TigerTagRead", "TigerTags are NFC Forum Type 2 tags such as NTAG213.")};
    if (report.content != taganalysis::Content::TigerTag)
        return {"no_data", OSC_TR("TigerTagRead", "The tag holds no TigerTag data.")};
    return {};
}
#endif // OSC_FEATURE_READ_FLOWS

Question losesSignature()
{
    return {"tigertag-signed", Question::Kind::Warning, OSC_TR("OpenPrintTagWrite", "Overwrite tag"),
            OSC_TR("TigerTagWrite", "This is a certified TigerTag+ of the manufacturer. Writing deletes its "
                                    "signature, and it cannot be restored."),
            OSC_TR("OpenPrintTagWrite", "Overwrite"), OSC_TR("TigerTagWrite", "Delete the signature")};
}

bool WriteFlow::start(tiger::Data data, Text *error, bool keepsPair)
{
    *this = WriteFlow();
    m_keepsPair = keepsPair;
    m_data = m_given = std::move(data);
    const std::vector<Text> errors = inputErrors(m_data);
    if (!errors.empty()) {
        *error = joined(errors);
        return false;
    }
    m_state = State::Checking;
    return true;
}

std::vector<Text> WriteFlow::check(const taganalysis::Report &report)
{
    if (m_state != State::Checking && m_state != State::Checked)
        return {}; // not started
    const std::vector<Text> reasons = writecheck::tigerTag(report);
    m_state = reasons.empty() ? State::Checked : State::Checking;
    // Never its passwords and keys
    m_report = {};
    m_report.identity = report.identity;
    m_report.content = report.content;
    m_report.contentDetail = report.contentDetail;
    m_report.tigerSignature = report.tigerSignature;
    m_data = m_given;
    if (m_keepsPair && report.content == Content::TigerTag && tiger::sameFilament(m_given, report.tiger)) {
        if (report.tiger.timestamp != 0)
            m_data.timestamp = report.tiger.timestamp;
        m_data.tagIndex = report.tiger.tagIndex;
    }
    return reasons;
}

FlowNext WriteFlow::refused(const std::string &code, const Text &message)
{
    return fail(code, message);
}

FlowNext WriteFlow::cleared()
{
    if (m_state != State::Checked)
        return {};
    m_result.identity = m_report.identity;
    m_result.signatureLost = m_report.tigerSignature == tiger::Signature::Valid;
    const bool own = m_report.content == Content::TigerTag;
    if (m_report.content == Content::Empty || (own && !m_result.signatureLost))
        return write();
    FlowNext out;
    out.kind = FlowNext::Kind::Ask;
    if (m_result.signatureLost)
        out.question = losesSignature();
    else
        out.question = writecheck::overwrites("tigertag-overwrite", m_report.content, m_report.contentDetail);
    m_state = State::Asking;
    return out;
}

FlowNext WriteFlow::answered(bool yes)
{
    if (m_state != State::Asking)
        return {};
    return yes ? write() : fail(code::Declined, OSC_TR("BambuClone", "Cancelled."));
}

// The reader reads back and compares
FlowNext WriteFlow::write()
{
    m_state = State::Writing;
    FlowNext out;
    out.kind = FlowNext::Kind::Send;
    out.description = OSC_STEP("TigerTagWrite", "Write TigerTag");
    out.command = {{SP_KEY_CMD, jsonString(SP_CMD_NTAG_WRITE)},
                   {SP_KEY_UID, jsonString(m_report.identity.uid)},
                   {SP_KEY_PAGE, jsonNumber(tiger::FirstPage)},
                   {SP_KEY_DATA, jsonString(toHex(tiger::build(m_data)))}};
    out.log = {gate::keepTagHint(false)};
    return out;
}

FlowNext WriteFlow::reply(const Reply &reply)
{
    if (m_state != State::Writing)
        return {};
    if (!reply.isOk()) {
        FlowNext out = fail(reply.code(), errorText(reply.message));
        out.readerError = true;
        return out;
    }
    m_state = State::Idle;
    FlowNext out;
    out.kind = FlowNext::Kind::Finished;
    out.message = OSC_TR("TigerTagWrite", "TigerTag written and checked.");
    return out;
}

FlowNext WriteFlow::noAnswer()
{
    return m_state == State::Writing ? fail(code::NoAnswer, noAnswerText()) : FlowNext();
}

FlowNext WriteFlow::notSent()
{
    return m_state == State::Writing ? fail(SP_ERR_BUSY, {}) : FlowNext(); // the sender told why
}

FlowNext WriteFlow::fail(const std::string &code, const Text &message)
{
    m_state = State::Idle;
    FlowNext out;
    out.code = code;
    out.message = message;
    return out;
}

} // namespace osc::tigertag
