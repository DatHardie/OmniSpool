#include "OsdTransfer.h"

#include <OscProtocol.h>
#include <OscTagIdentity.h>

#include <algorithm>
#include <utility>

namespace osd {

namespace {

// Of the Spoolman server
osc::Text problemOf(Secrets::State state)
{
    return state == Secrets::State::Newer ? Secrets::notSavedNewer() : Secrets::text(state);
}

} // namespace

void Transfer::drop()
{
    osc::pwexport::wipe(&m_content);
    osc::wipe(&m_server.password);
    m_server = {};
    m_next = m_count = 0;
    if (m_asks != Asks::Nothing)
        ++m_revision;
    m_asks = Asks::Nothing;
}

void Transfer::end(const char *code, const osc::Text &message)
{
    drop();
    m_answer = {};
    m_answer.code = code;
    m_answer.message = message;
    m_answered = true;
}

bool Transfer::takeAnswer(Answer *answer)
{
    if (!m_answered)
        return false;
    m_answered = false;
    *answer = std::move(m_answer);
    return true;
}

void Transfer::add(Line *line, long long nowMs)
{
    const osc::pwexport::Password password{std::move(line->password.name), {}, {}};
    const Secret pwd(line->password.pwd), pack(line->password.pack);
    osc::wipe(&line->password.pwd); // moving would leave short ones
    osc::wipe(&line->password.pack);
    if (line->index == 0) {
        drop();
        m_count = line->count;
    }
    if (line->count < 1 || line->count > osc::pwexport::MaxTransferLines || line->count != m_count || line->index != m_next)
        return end(SP_ERR_INVALID_ARGUMENT, osc::Text("", "The lines do not follow each other."));
    if (!line->uid.empty() && !osc::tagid::isUid(line->uid))
        return end(SP_ERR_INVALID_ARGUMENT, osc::Text("", "Invalid UID."));
    if (!osc::pwexport::isDeviceName(password.name) || pwd.bytes.size() != 4 || pack.bytes.size() != 2)
        return end(SP_ERR_INVALID_ARGUMENT, osc::Text("", "This device cannot save the name or the password."));
    if (m_passwords->isOpen()) // a process writes
        return end(SP_ERR_BUSY, osc::Text("", "The device is in use."));
    if (line->index == 0) {
        // Nothing asked if nothing can be saved
        Passwords::State state = m_passwords->open();
        m_passwords->close();
        if (state == Passwords::State::Ok)
            state = m_passwords->key(); // open() needs no card without passwords
        if (state != Passwords::State::Ok && (state != Passwords::State::NoKey || m_passwords->stored()))
            return end(SP_ERR_NO_STORAGE, Passwords::text(state));
        m_content.passwords.reserve(static_cast<std::size_t>(line->count)); // no copies while it grows
    }
    const auto same = std::find_if(m_content.passwords.begin(), m_content.passwords.end(),
                                   [&](const auto &p) { return p.name == password.name; });
    if (same == m_content.passwords.end())
        m_content.passwords.push_back({password.name, pwd.bytes, pack.bytes});
    else if (same->pwd != pwd.bytes || same->pack != pack.bytes)
        return end(SP_ERR_INVALID_ARGUMENT, osc::Text("", "Two passwords have the same name."));
    if (!line->uid.empty())
        m_content.linked.emplace_back(line->uid, password.name);
    ++m_next;
    if (m_next < m_count) {
        m_untilMs = nowMs + GapMs;
        m_answer = {};
        m_answered = true;
        return;
    }
    m_untilMs = nowMs + line->waitMs;
    m_asks = Asks::Save;
    ++m_revision;
}

void Transfer::add(Server *server, long long nowMs)
{
    const Secret password(server->password);
    osc::wipe(&server->password);
    drop();
    const std::string user = osc::trimmed(server->user);
    if (const osc::Text problem = osc::spoolman::deviceProblem(server->address, user, password.bytes); !problem.isEmpty())
        return end(SP_ERR_INVALID_ARGUMENT, problem);
    if (m_spoolman->isWriting())
        return end(SP_ERR_BUSY, osc::Text("", "The device is in use."));
    // Nothing asked if nothing can be saved
    const Secrets::State key = m_spoolman->key();
    if (key != Secrets::State::Ok && key != Secrets::State::NoKey)
        return end(SP_ERR_NO_STORAGE, problemOf(key));
    m_server.address = osc::spoolman::parseServer(server->address, nullptr).text();
    m_server.user = user;
    m_server.password.reserve(Spoolman::MaxPassword + 1); // no copies while it grows
    if (!user.empty())
        m_server.password.append(password.bytes);
    m_next = m_count = 1;
    m_untilMs = nowMs + server->waitMs;
    m_asks = Asks::Save;
    ++m_revision;
}

void Transfer::cancel()
{
    if (m_asks != Asks::Nothing)
        end(SP_ERR_CANCELLED, osc::Text("", "Cancelled by the PC."));
}

void Transfer::tick(long long nowMs)
{
    if (m_count == 0 || nowMs < m_untilMs)
        return;
    if (m_asks == Asks::Nothing)
        drop();
    else
        end(SP_ERR_NOT_ACCEPTED, osc::Text("", "Nobody confirmed it on the screen in time."));
}

std::vector<std::string> Transfer::names() const
{
    std::vector<std::string> names;
    for (const osc::pwexport::Password &password : m_content.passwords)
        names.push_back(password.name);
    return names;
}

void Transfer::answer(bool yes)
{
    if (m_asks == Asks::Nothing)
        return;
    if (!yes)
        return end(SP_ERR_NOT_ACCEPTED, osc::Text("", "Declined on the screen."));
    Passwords::Merged merged;
    Secrets::State state;
    if (isServer()) {
        state = m_spoolman->take(m_server.address, m_server.user, m_server.password, m_asks == Asks::Key);
    } else {
        state = m_passwords->open();
        if (state == Secrets::State::Ok)
            state = m_passwords->merge(m_content, m_asks == Asks::Key, &merged);
        m_passwords->close();
    }
    if (state == Secrets::State::NoKey && m_asks == Asks::Save && (isServer() || !m_passwords->stored())) {
        m_asks = Asks::Key;
        ++m_revision;
        return;
    }
    if (state != Secrets::State::Ok)
        return end(SP_ERR_NO_STORAGE, isServer() ? problemOf(state) : Passwords::text(state));
    end("", {});
    m_answer.saved = true;
    m_answer.added = merged.added;
    m_answer.renamed = merged.renamed;
}

} // namespace osd
