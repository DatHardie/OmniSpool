#include "OsdSession.h"

#include "../data/OsdOpenPrintTag.h"
#include "OsdArbiter.h"
#include "OsdAsk.h"

#include <OscProtocol.h>
#include <OscWriteCheck.h>

#include <utility>

namespace osd {

namespace {

// Own choice: quick, but idle for the PC
constexpr int WatchMs = 300;        // one search for a tag
constexpr int ReadMs = 5000;        // for a tag while it is read
constexpr int ReturnMs = osc::Splitter::TagWaitMs; // for a tag while writing
constexpr int PauseMs = 200;        // between two searches
constexpr int PresentPauseMs = 700; // while a tag lies there
constexpr int AgainMs = 2000;       // until an unreadable tag is read again
constexpr int LostMs = 500;         // shorter gaps are nothing
constexpr int NoReaderPauseMs = 3000;
constexpr int BusyPauseMs = 300;
constexpr int Misses = 2; // one lost answer is no removal
constexpr int Losses = 3; // analyses, a tag may still move
constexpr int LightFails = 3;
constexpr int Type5Blocks = 2048; // more would fill the RAM
constexpr int WaitMs = 60000; // for the tag of a process

osc::JsonObject command(const char *name)
{
    return {{SP_KEY_CMD, osc::jsonString(name)}};
}

bool isLost(const std::string &code)
{
    return code == SP_ERR_NO_TAG || code == SP_ERR_TAG_LOST || code == SP_ERR_TAG_MISMATCH;
}

} // namespace

Session::Session(Hooks hooks)
    : m_hooks(std::move(hooks)), m_reader(m_hooks.hmac, m_hooks.render),
      m_analyzer({m_hooks.hmac, m_hooks.parseJson, &openprinttag::shipped(), m_hooks.dump,
                  [this] { return m_reader.info().hasFullRaw(); }, Type5Blocks})
{
}

void Session::idle(View::Tag tag, long long nextMs)
{
    m_doing = Doing::Nothing;
    m_nextMs = nextMs;
    m_afterPc = m_afterPc || tag == View::Tag::PcBusy;
    if (tag != View::Tag::Present && !m_mode) // a refusal still names its tag
        m_view.card = {};
    if (tag == View::Tag::PcBusy)
        m_view.last = {}; // the PC may write it
    if (tag != View::Tag::Present && tag != View::Tag::Failed) {
        m_seenUid.clear();
        if (tag != View::Tag::Checking)
            m_view.uid.clear();
    }
    restartBar();
    if (m_view.tag != tag) {
        m_view.tag = tag;
        changed();
    }
}

void Session::restartBar()
{
    m_bar = {};
    showBar();
}

void Session::showBar()
{
    if (m_view.done != m_bar.done() || m_view.total != m_bar.total())
        ++m_stepRevision;
    m_view.done = m_bar.done();
    m_view.total = m_bar.total();
}

void Session::progress(int done, int total)
{
    if (m_doing == Doing::Ping || m_doing == Doing::Watch)
        return;
    m_bar.command(done, total);
    showBar();
}

// ---- Tag on the reader

void Session::tick(long long nowMs)
{
    if (m_reader.timedOut(nowMs)) {
        noAnswer(nowMs);
        return;
    }
    if (m_view.state == View::State::Ask && nowMs >= m_endMs)
        answer(false, nowMs); // else the PC never gets the reader
    if (m_doing != Doing::Nothing || (m_mode && !hasEnded() && m_refusedUid.empty()))
        return;
    if (!m_claimed && m_hooks.pcActive()) {
        m_reader.setInfo({}); // the PC may choose another reader
        idle(View::Tag::PcBusy, nowMs);
        return;
    }
    if (nowMs < m_nextMs)
        return;
    if (m_reader.info().valid)
        watch(nowMs);
    else
        ping(nowMs);
}

void Session::ping(long long nowMs)
{
    osc::Text error;
    if (m_reader.start(command(SP_CMD_PING), 0, nowMs, &error))
        m_doing = Doing::Ping;
}

// "select" probes for magic features, "raw" only reads
void Session::watch(long long nowMs)
{
    m_light = !m_lyingUid.empty() && !isType5Uid(m_lyingUid) && m_misses == 0 && m_lightFails < LightFails;
    osc::JsonObject request = command(m_light ? SP_CMD_RAW : SP_CMD_SELECT);
    if (m_light) {
        osc::jsonInsert(&request, SP_KEY_WUPA, osc::jsonBool(true));
        osc::jsonInsert(&request, SP_KEY_DATA, osc::jsonString("3000")); // READ, block 0
        osc::jsonInsert(&request, SP_KEY_CRC, osc::jsonBool(true));
    }
    osc::Text error;
    if (m_reader.start(request, m_light ? 0 : WatchMs, nowMs, &error))
        m_doing = Doing::Watch;
}

void Session::watchAgain(long long nextMs)
{
    m_doing = Doing::Nothing;
    m_nextMs = nextMs;
}

void Session::watched(const osc::Reply &reply, long long nowMs)
{
    using Tag = View::Tag;
    const std::string code = reply.code();
    const std::string uid = osc::tagid::cleanUid(osc::stringAt(reply.message, SP_KEY_UID));
    if (code == SP_ERR_NO_READER || code == SP_ERR_BUSY || !m_reader.info().hasChip()) {
        if (m_claimed) {
            searchAny(nowMs); // reports it
        } else if (code == SP_ERR_BUSY) {
            idle(Tag::PcBusy, nowMs + BusyPauseMs);
        } else if (code == SP_ERR_NO_READER) {
            idle(Tag::NoReader, nowMs + NoReaderPauseMs);
        } else {
            m_reader.setInfo({}); // plugged in meanwhile: ask again
            idle(Tag::Starting, nowMs);
        }
    } else if (reply.isOk() && !uid.empty()) {
        m_misses = 0;
        if (m_light)
            m_lightFails = 0;
        tagFound(uid, nowMs);
    } else if (code == SP_ERR_SEVERAL_TAGS && !m_refusedUid.empty() && nowMs < m_endMs) {
        watchAgain(nowMs + PauseMs); // both while swapping
    } else {
        if (m_light)
            ++m_lightFails;
        if (!m_lyingUid.empty() && ++m_misses < Misses)
            watchAgain(nowMs);
        else
            tagGone(nowMs, code == SP_ERR_SEVERAL_TAGS ? osc::errorText(reply.message) : osc::Text());
    }
}

void Session::tagFound(const std::string &uid, long long nowMs)
{
    const bool placed = m_lyingKnown && uid != m_lyingUid;
    if (uid != m_lyingUid) {
        m_lightFails = 0;
        m_lost = 0;
    }
    m_lyingUid = m_view.uid = uid;
    m_lyingKnown = true;
    m_view.lifted = false;
    if (placed) {
        ++m_view.placed;
        m_view.laid += !m_afterPc;
        if (hasEnded()) {
            m_view.last = {}; // may have changed meanwhile
            m_reread = m_view.state == View::State::Done;
        }
    }
    m_afterPc = false;
    if (m_mode && !hasEnded()) {
        if (uid == m_refusedUid)
            waitForOther(uid, nowMs);
        else
            searchAny(nowMs);
    } else if (m_view.state == View::State::Done && placed && m_view.caution.isEmpty()) {
        leave(nowMs); // on to the next tag
    } else if (m_mode && m_reread) {
        analyse(nowMs);
    } else if (m_mode || (uid == m_seenUid && (m_view.tag != View::Tag::Failed || nowMs < m_againMs))) {
        watchAgain(nowMs + PresentPauseMs);
    } else {
        if (uid != osc::tagid::cleanUid(m_view.last.uid))
            m_view.last = {};
        if (uid != m_seenUid) { // else the error stays meanwhile
            m_view.card = {};
            m_view.tag = View::Tag::Checking;
            changed();
        }
        analyse(nowMs);
    }
}

// Not empty: several lie there, none is used
void Session::tagGone(long long nowMs, const osc::Text &several)
{
    m_lyingUid.clear();
    m_lyingKnown = true;
    m_afterPc = false;
    m_misses = 0;
    m_lost = 0;
    m_reread = false;
    if (!m_mode && several.isEmpty() && !m_view.last.uid.empty() && !std::exchange(m_view.lifted, true))
        changed();
    if (m_mode && !hasEnded())
        searchAny(nowMs);
    else if (m_mode)
        watchAgain(nowMs + PauseMs); // the result stays
    else if (several.isEmpty())
        idle(View::Tag::None, nowMs + PauseMs);
    else {
        m_seenUid.clear(); // the one left is read anew
        m_view.uid.clear();
        fail(several, nowMs + PauseMs);
    }
}

void Session::fail(const osc::Text &error, long long nextMs)
{
    if (m_view.error.render() != error.render())
        changed();
    m_view.error = error;
    idle(View::Tag::Failed, nextMs);
}

// ---- Analysis, for start screen or mode

void Session::analyse(long long nowMs)
{
    m_doing = Doing::Analyse;
    restartBar();
    m_outdated = false;
    m_passwordProblem = {};
    m_hasPasswords = false;
    proceed(m_analyzer.start({}), nowMs);
}

void Session::proceed(osc::Analyzer::Next next, long long nowMs)
{
    using Kind = osc::Analyzer::Next::Kind;
    for (;;) {
        switch (next.kind) {
        case Kind::Send: {
            // The first command waits for the tag
            if (m_view.state == View::State::Wait && osc::stringAt(next.command, SP_KEY_CMD) != SP_CMD_SELECT) {
                if (m_searched) {
                    ++m_view.laid;
                    m_lyingKnown = false; // the next watch does not count it again
                }
                m_endMs = nowMs + WaitMs; // it may slip away
                show(View::State::Check);
            }
            m_bar.step(next.done, next.total);
            showBar();
            // Else the reader waits 10 s
            if (osc::stringAt(next.command, SP_KEY_CMD) != SP_CMD_SELECT)
                osc::jsonInsert(&next.command, SP_KEY_TIMEOUT, osc::jsonNumber(ReadMs));
            osc::Text error;
            if (m_reader.start(next.command, WatchMs, nowMs, &error))
                return;
            next = m_analyzer.notSent();
            break;
        }
        case Kind::Passwords: {
            // Not even a password: some tags count them
            if (const std::string uid = osc::tagid::cleanUid(m_analyzer.report().identity.uid);
                m_mode && !m_reread && isKept(uid))
                return waitForOther(uid, nowMs);
            std::vector<osc::Bytes> saved = passwords();
            // Unasked never if the tag counts wrong ones
            next = m_analyzer.passwords(saved, m_mode && !m_reread);
            for (osc::Bytes &password : saved)
                osc::wipe(&password);
            break;
        }
        case Kind::Finished:
            analysed(nowMs);
            return;
        case Kind::Failed:
            analysisFailed(next, nowMs);
            return;
        }
    }
}

std::vector<osc::Bytes> Session::passwords()
{
    const std::string &uid = m_analyzer.report().identity.uid;
    std::vector<osc::Bytes> saved;
    if (m_mode && !m_reread)
        saved = m_mode->passwords(uid);
    else if (m_hooks.passwords)
        saved = m_hooks.passwords(uid, &m_passwordProblem);
    m_hasPasswords = !saved.empty();
    return saved;
}

void Session::explain(std::vector<osc::Text> *reasons, bool reset) const
{
    const osc::taganalysis::Report &report = m_analyzer.report();
    if (!needsPassword(*reasons, report, reset))
        return;
    if (!m_passwordProblem.isEmpty())
        reasons->push_back(m_passwordProblem);
    else if (m_hasPasswords && osc::writecheck::countsPasswords(report))
        replaceUnknown(reasons, OSC_TR("OsdSession", "A password protects the tag, and it counts wrong ones. The saved "
                                                     "password is only tried when writing or resetting."));
}

Card Session::cardOfTag()
{
    const osc::taganalysis::Report &report = m_analyzer.report();
    // The analysis asks for none on NFC-V tags
    const bool type5 = report.family == osc::taganalysis::Family::Type5;
    if (type5 && osc::writecheck::passwordUnknown(report)) {
        for (osc::Bytes &password : passwords())
            osc::wipe(&password);
    }
    Card card = cardOf(report, m_hooks.parseJson, m_hasPasswords, m_hooks.tiger);
    card.needsPassword = needsPassword(card.resetBlockers, report, true);
    explain(&card.resetBlockers, true);
    m_analyzer.wipePasswords();
    return card;
}

void Session::analysed(long long nowMs)
{
    const osc::taganalysis::Report &report = m_analyzer.report();
    m_lost = 0;
    if (m_reread) { // the result stays on the screen
        m_view.last = cardOfTag();
        m_lastByMode = m_reread = false;
        watchAgain(nowMs + PresentPauseMs);
        return;
    }
    if (!m_mode) {
        m_seenUid = m_outdated ? std::string() : osc::tagid::cleanUid(report.identity.uid);
        m_view.last = m_view.card = cardOfTag();
        m_lastByMode = false;
        idle(View::Tag::Present, nowMs + PresentPauseMs);
        return;
    }
    m_view.last = m_view.card = cardOf(report, m_hooks.parseJson, false, m_hooks.tiger);
    m_lastByMode = true;
    const std::string uid = osc::tagid::cleanUid(report.identity.uid);
    if (isKept(uid)) {
        waitForOther(uid, nowMs);
        return;
    }
    m_view.reasons = m_mode->check(report);
    m_view.keepHint = m_mode->keepHint(); // by the kind of tag
    if (!m_mode->writes()) {
        proceed(m_view.reasons.empty() ? m_mode->cleared() : m_mode->refused(osc::gate::Refused, {}), nowMs);
        return;
    }
    const osc::gate::Verdict verdict = osc::gate::decide(m_hooks.render(m_mode->gateName()), report, m_view.reasons);
    m_view.resetUid = verdict.reset.possible() ? report.identity.uid : std::string();
    m_view.warning = verdict.warning;
    proceed(verdict.cleared ? m_mode->cleared() : m_mode->refused(verdict.code, verdict.message), nowMs);
}

void Session::analysisFailed(const osc::Analyzer::Next &next, long long nowMs)
{
    using Tag = View::Tag;
    if (m_reread) {
        m_analyzer.wipePasswords();
        m_reread = isLost(next.code) && ++m_lost < Losses;
        watchAgain(nowMs + PauseMs);
        return;
    }
    if (m_mode) {
        if (isLost(next.code) && nowMs < m_endMs) {
            m_searched = m_view.state == View::State::Wait;
            analyse(nowMs);
            return;
        }
        if (!isLost(next.code))
            m_view.last = {}; // another tag or content
        if (!m_mode->writes()) {
            proceed(m_mode->refused(next.code, next.error), nowMs);
            return;
        }
        const osc::gate::Verdict verdict =
            osc::gate::failed(m_hooks.render(m_mode->gateName()), m_hooks.render(next.error), next.code);
        proceed(m_mode->refused(verdict.code, verdict.message), nowMs);
        return;
    }
    m_analyzer.wipePasswords();
    const bool again = m_view.tag == Tag::Failed; // unseen, the last error stays
    if (isLost(next.code) && (again || ++m_lost < Losses)) {
        m_againMs = nowMs + AgainMs;
        idle(again ? Tag::Failed : Tag::Checking, nowMs + PauseMs); // lifted, or still moving
    } else if (next.code == SP_ERR_BUSY) {
        idle(Tag::PcBusy, nowMs + BusyPauseMs);
    } else if (next.code == SP_ERR_NO_READER) {
        idle(Tag::NoReader, nowMs + NoReaderPauseMs);
    } else {
        m_seenUid = m_lyingUid;
        m_againMs = nowMs + AgainMs;
        m_lost = 0;
        m_view.last = {}; // may be another content
        fail(next.error, nowMs + PresentPauseMs);
    }
}

// ---- Process of a mode

void Session::show(View::State state)
{
    m_view.state = state;
    if (state == View::State::Write && m_view.writes)
        m_view.last = {}; // no longer true
    m_view.sparedTag = !m_sparedUid.empty() && m_refusedUid == m_sparedUid;
    ++m_view.shown;
    m_searched = false;
    restartBar();
    changed();
}

void Session::searches(int waitedMs, long long nowMs)
{
    const bool works = m_view.state == View::State::Check || m_view.state == View::State::Write;
    if (!works)
        m_worksFrom = nowMs;
    const bool lost = works && waitedMs >= LostMs && nowMs - m_worksFrom >= LostMs;
    if (std::exchange(m_view.lost, lost) != lost)
        changed();
}

void Session::spare(const std::string &uid)
{
    if (!m_mode)
        m_sparedUid = osc::tagid::cleanUid(uid);
}

bool Session::isKept(const std::string &uid) const
{
    return !uid.empty() && (uid == m_writtenUid || uid == m_sparedUid);
}

void Session::begin(std::shared_ptr<Mode> mode, long long nowMs, const std::string &otherThan)
{
    if (!mode || m_mode)
        return;
    if (!otherThan.empty())
        m_refusedUid = osc::tagid::cleanUid(otherThan);
    else if (m_lyingKnown && !m_sparedUid.empty() && m_lyingUid == m_sparedUid)
        m_refusedUid = m_sparedUid;
    m_reader.abandon();
    m_doing = Doing::Nothing;
    m_reread = false;
    m_mode = std::move(mode);
    m_view.title = m_mode->title();
    m_view.subtitle = m_mode->subtitle();
    m_view.message = {};
    m_view.warning = {};
    m_view.caution = {};
    m_view.card = {};
    m_view.reasons.clear();
    m_view.code.clear();
    m_view.resetUid.clear();
    m_view.uidMayDiffer = false;
    m_view.cloneUid.clear();
    m_view.subject = m_mode->subject();
    m_view.keepHint = m_mode->keepHint();
    m_view.repeats = m_mode->repeats();
    m_view.writes = m_mode->writes();
    m_claimed = m_hooks.claim();
    osc::FlowNext failed;
    if (!m_claimed) {
        failed.code = SP_ERR_BUSY;
        failed.message = pcUsesReader();
        end(failed);
        return;
    }
    if (!m_mode->start(&failed.message)) {
        failed.code = SP_ERR_INVALID_ARGUMENT;
        end(failed);
        return;
    }
    m_endMs = nowMs + WaitMs;
    m_view.otherTag = !m_refusedUid.empty();
    show(View::State::Wait);
    search(nowMs);
}

bool Session::hasEnded() const
{
    using State = View::State;
    return m_view.state == State::Done || m_view.state == State::Refused || m_view.state == State::Failed;
}

void Session::search(long long nowMs)
{
    if (!m_reader.info().valid)
        ping(nowMs);
    else if (!m_refusedUid.empty())
        watch(nowMs);
    else
        analyse(nowMs);
}

std::vector<osc::Text> Session::openSpoolReasons(const osc::Bytes &ndefMessage, osc::TagProtection protection,
                                                 bool *ok) const
{
    *ok = !m_mode && m_view.tag == View::Tag::Present;
    if (!*ok)
        return {};
    std::vector<osc::Text> reasons = osd::openSpoolReasons(m_analyzer.report(), ndefMessage, protection,
                                                           protection != osc::TagProtection::Password);
    if (m_analyzer.report().family != osc::taganalysis::Family::Type5)
        explain(&reasons);
    return reasons;
}

std::vector<osc::Text> Session::openPrintTagReasons(const osc::opt::Request &request, bool *ok) const
{
    *ok = !m_mode && m_view.tag == View::Tag::Present;
    if (!*ok)
        return {};
    std::vector<osc::Text> reasons =
        osd::openPrintTagReasons(m_analyzer.report(), request,
                                 m_hasPasswords || request.protection == osc::TagProtection::Password);
    explain(&reasons);
    return reasons;
}

std::vector<osc::Text> Session::tigerTagReasons(bool *ok) const
{
    *ok = !m_mode && m_view.tag == View::Tag::Present;
    if (!*ok)
        return {};
    std::vector<osc::Text> reasons = osc::writecheck::tigerTag(m_analyzer.report());
    // No password helps against the others
    if (!reasons.empty() && reasons.front().meaning() == osc::Text::Meaning::PasswordUnknown)
        explain(&reasons);
    return reasons;
}

// Any tag, also the one before
void Session::searchAny(long long nowMs)
{
    m_refusedUid.clear();
    if (m_view.otherTag) {
        m_view.otherTag = m_view.sparedTag = false;
        changed();
    }
    analyse(nowMs);
}

// The finished tag still lies there
void Session::waitForOther(const std::string &uid, long long nowMs)
{
    if (nowMs >= m_endMs) {
        if (isKept(uid))
            leave(nowMs);
        else
            searchAny(nowMs);
        return;
    }
    m_refusedUid = uid;
    if (m_view.state != View::State::Wait || !m_view.otherTag) {
        m_view.otherTag = true;
        show(View::State::Wait);
    }
    watchAgain(nowMs + PauseMs);
}

void Session::retry(long long nowMs)
{
    const bool next = m_view.state == View::State::Done && m_view.repeats;
    if (!next && m_view.state != View::State::Refused && m_view.state != View::State::Failed)
        return;
    std::shared_ptr<Mode> mode = std::move(m_mode);
    m_mode.reset();
    if (!mode)
        return;
    const bool gone = m_lyingKnown && m_lyingUid.empty();
    m_refusedUid = next && !gone ? m_writtenUid : std::string();
    mode->takeAnyTag();
    begin(std::move(mode), nowMs);
}

void Session::answer(bool yes, long long nowMs)
{
    if (!m_mode || m_view.state != View::State::Ask)
        return;
    m_view.question = {};
    if (yes)
        show(View::State::Write);
    proceed(m_mode->answered(yes), nowMs);
}

void Session::leave(long long nowMs)
{
    if (!m_mode || m_view.state == View::State::Write)
        return;
    // Read since: no need to do it again
    const bool known = m_view.state == View::State::Done && !m_reread && !m_lastByMode && m_lyingKnown && !m_lyingUid.empty()
        && m_lyingUid == osc::tagid::cleanUid(m_view.last.uid);
    m_reader.abandon();
    m_mode.reset();
    m_analyzer.wipePasswords();
    m_refusedUid.clear();
    m_writtenUid.clear();
    m_sparedUid.clear();
    m_reread = false;
    m_view.otherTag = false;
    m_view.lifted = m_lyingKnown && m_lyingUid.empty() && !m_view.last.uid.empty();
    if (m_claimed)
        m_hooks.release();
    m_claimed = false;
    m_view.question = {};
    show(View::State::None);
    if (!known)
        return idle(View::Tag::None, nowMs); // the tag is read anew
    m_seenUid = m_outdated ? std::string() : m_lyingUid;
    m_view.card = m_view.last;
    idle(View::Tag::Present, nowMs);
}

void Session::forgetLast()
{
    m_view.last = {};
    m_view.lifted = false;
    changed();
}

void Session::checkAgain()
{
    m_seenUid.clear();
    m_outdated = true;
}

void Session::proceed(osc::FlowNext next, long long nowMs)
{
    using Kind = osc::FlowNext::Kind;
    for (;;) {
        for (const osc::Text &line : next.log)
            m_view.message = line;
        switch (next.kind) {
        case Kind::Send: {
            if (m_view.state != View::State::Write)
                show(View::State::Write);
            m_bar.stage(next.stage, next.stages);
            m_bar.step(next.done, next.total, next.part);
            showBar();
            m_doing = Doing::Flow;
            osc::Text error;
            if (m_reader.start(next.command, ReturnMs, nowMs, &error))
                return;
            m_view.message = error;
            next = m_mode->notSent();
            break;
        }
        case Kind::Ask:
            m_doing = Doing::Nothing;
            m_endMs = nowMs + AskMs;
            m_view.question = next.question;
            show(View::State::Ask);
            return;
        case Kind::Fetch:
            next = m_mode->fetch(next.password);
            break;
        case Kind::Run:
            if (m_view.state != View::State::Write)
                show(View::State::Write);
            m_doing = Doing::Job;
            m_bar.stage(next.stage, next.stages);
            runJob(m_mode->startJob(), nowMs);
            return;
        case Kind::Finished:
        case Kind::Failed:
            end(next);
            if (next.kind == Kind::Failed && next.code == osc::code::Declined)
                leave(nowMs);
            return;
        }
    }
}

void Session::runJob(osc::JobNext next, long long nowMs)
{
    using Kind = osc::JobNext::Kind;
    while (next.kind == Kind::Send) {
        m_bar.step(next.done, next.total, next.part);
        showBar();
        osc::Text error;
        if (m_reader.start(next.command, ReturnMs, nowMs, &error))
            return;
        next = m_mode->jobNotSent();
    }
    proceed(m_mode->jobEnded(next), nowMs);
}

void Session::end(const osc::FlowNext &next)
{
    m_doing = Doing::Nothing;
    m_nextMs = 0;
    m_lyingKnown = false;
    m_misses = 0;
    m_analyzer.wipePasswords();
    if (m_claimed)
        m_hooks.release();
    m_claimed = false;
    if (next.readerError)
        m_view.message = osc::errorText({{SP_KEY_CODE, osc::jsonString(next.code)},
                                         {SP_KEY_ERROR, osc::jsonString(next.message.render())}});
    else if (!next.message.isEmpty() || next.kind == osc::FlowNext::Kind::Finished)
        m_view.message = next.message;
    m_view.code = next.code;
    m_view.question = {};
    m_view.subject = m_mode->subject(); // read meanwhile
    if (next.kind == osc::FlowNext::Kind::Finished) {
        m_writtenUid = osc::tagid::cleanUid(m_analyzer.report().identity.uid);
        m_view.caution = m_mode->caution();
        m_view.cloneUid = m_mode->dumpUid();
        m_reread = m_view.last.uid.empty();
        show(View::State::Done);
        return;
    }
    if (next.hint == osc::FlowNext::Hint::Reset) {
        m_view.resetUid = m_analyzer.report().identity.uid;
        m_view.uidMayDiffer = next.uidMayDiffer;
    }
    show(m_view.reasons.empty() ? View::State::Failed : View::State::Refused);
}

// ---- Answers of the reader part

void Session::received(const Incoming &message, long long nowMs)
{
    if (message.kind == Incoming::Kind::Progress) {
        if (m_reader.isCurrent(message.id) && !m_reader.isSplit())
            progress(message.done, message.total);
        return;
    }
    const std::optional<osc::Reply> reply = m_reader.received(message, nowMs);
    if (!reply) {
        if (m_reader.isBusy() && m_reader.total() > 0)
            progress(m_reader.done(), m_reader.total());
        return;
    }
    switch (m_doing) {
    case Doing::Nothing:
        break;
    case Doing::Ping:
        m_reader.setInfo(message.info);
        m_view.nfcV = message.info.hasRf(SP_RF_15693);
        m_view.fullRaw = message.info.hasFullRaw();
        changed();
        if (m_claimed)
            message.info.valid ? search(nowMs) : searchAny(nowMs);
        else if (!message.info.valid)
            idle(View::Tag::Starting, nowMs + NoReaderPauseMs);
        else if (message.info.hasChip())
            idle(View::Tag::None, nowMs);
        else
            idle(View::Tag::NoReader, nowMs);
        break;
    case Doing::Watch:
        watched(*reply, nowMs);
        break;
    case Doing::Analyse:
        proceed(m_analyzer.reply(*reply), nowMs);
        break;
    case Doing::Flow:
        proceed(m_mode->reply(*reply), nowMs);
        break;
    case Doing::Job:
        runJob(m_mode->jobReply(*reply), nowMs);
        break;
    }
}

void Session::noAnswer(long long nowMs)
{
    switch (m_doing) {
    case Doing::Nothing:
        break;
    case Doing::Ping:
    case Doing::Watch:
        if (m_claimed) {
            searchAny(nowMs); // reports it
            break;
        }
        m_reader.setInfo({});
        idle(View::Tag::Starting, nowMs);
        break;
    case Doing::Analyse:
        proceed(m_analyzer.noAnswer(), nowMs);
        break;
    case Doing::Flow:
        proceed(m_mode->noAnswer(), nowMs);
        break;
    case Doing::Job:
        runJob(m_mode->jobNoAnswer(), nowMs);
        break;
    }
}

} // namespace osd
