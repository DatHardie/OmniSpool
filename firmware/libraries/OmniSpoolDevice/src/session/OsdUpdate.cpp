#include "OsdUpdate.h"

#include <utility>

namespace osd {

namespace {

constexpr const char *Format = "omnispool-update/1";

// "https://host:80/a" -> "https" and "host:80"; false: other text
bool split(const std::string &url, std::string *scheme, std::string *host)
{
    const std::size_t end = url.find("://");
    if (end == std::string::npos)
        return false;
    *scheme = url.substr(0, end);
    const std::size_t from = end + 3, to = url.find_first_of("/?#", from);
    *host = url.substr(from, to == std::string::npos ? to : to - from);
    if (host->empty())
        return false;
    for (char &c : *host) {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
        // No user name, no other letters
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ':'))
            return false;
    }
    return true;
}

} // namespace

bool Update::mayFollow(const std::string &base, const std::string &url)
{
    constexpr std::string_view Downloads = ".githubusercontent.com";
    std::string from, home, scheme, host;
    if (url.size() > 2000 || !split(base, &from, &home) || !split(url, &scheme, &host) || scheme != from)
        return false;
    for (const char c : url) {
        if (c <= ' ' || c > '~')
            return false;
    }
    return host == home || (host.size() > Downloads.size()
                            && host.compare(host.size() - Downloads.size(), Downloads.size(), Downloads) == 0);
}

bool Update::read(const osc::Bytes &file, Offer *offer, osc::Text *error) const
{
    const std::size_t end = file.find('\n');
    const osc::Bytes text = file.substr(0, end);
    std::string code = end == osc::Bytes::npos ? std::string() : file.substr(end + 1);
    while (!code.empty() && (code.back() == '\n' || code.back() == '\r'))
        code.pop_back();
    osc::Bytes signature;
    // Nothing of it is used before this
    if (!osc::pwexport::fromBase64(code, &signature) || signature.size() != 64 || !m_port.isGenuine(signature, text)) {
        *error = OSC_TR("OsdUpdate", "The signature of the update is not valid. Nothing was changed.");
        return false;
    }
    osc::JsonObject object;
    if (!m_parse(text, &object) || osc::stringAt(object, "format") != Format) {
        *error = OSC_TR("OsdUpdate", "This firmware cannot read the update. Flash the new one from the PC.");
        return false;
    }
    const int size = osc::intAt(object, "size", -1);
    offer->version = osc::intAt(object, "fw", -1);
    const std::string hash = osc::stringAt(object, "sha256");
    if (osc::stringAt(object, "board") != m_board || offer->version < 1 || size < 1 || hash.size() != 64
        || !osc::fromHex(hash, &offer->sha256) || offer->sha256.size() != 32) {
        *error = OSC_TR("OsdUpdate", "The update is not for this device.");
        return false;
    }
    offer->size = static_cast<std::uint32_t>(size);
    if (offer->size > m_port.room) {
        *error = OSC_TR("OsdUpdate", "The update is too large for this device.");
        return false;
    }
    return true;
}

void Update::to(UpdateView::State state)
{
    m_view.state = state;
    ++m_revision;
}

void Update::fail(const osc::Text &message)
{
    m_view.message = message;
    to(UpdateView::State::Failed);
}

void Update::look(bool online)
{
    if (runs())
        return;
    m_view = {};
    if (!online)
        return fail(OSC_TR("OsdUpdate", "No Wi-Fi connection."));
    to(UpdateView::State::Looking);
    m_port.get(file(".ota"));
}

void Update::install()
{
    if (m_view.state != UpdateView::State::Found)
        return;
    if (!m_claimed && !m_port.claim())
        return fail(OSC_TR("OsdUpdate", "The PC is using the reader. Try again when it is done."));
    m_claimed = true;
    m_view.loaded = 0;
    to(UpdateView::State::Loading);
    m_port.install(file(".ota.bin"), m_offer.size, m_offer.sha256, m_offer.version);
}

void Update::cancel()
{
    const bool asked = m_view.state == UpdateView::State::Looking || m_view.state == UpdateView::State::Loading;
    if (m_view.state == UpdateView::State::Idle || m_view.state == UpdateView::State::Done || (asked && !m_port.abandon()))
        return;
    m_view = {};
    to(UpdateView::State::Idle);
}

void Update::tick(long long nowMs)
{
    if (m_claimed && !runs() && !m_port.busy()) {
        m_port.release();
        m_claimed = false;
    }
    if (m_view.state == UpdateView::State::Done) {
        if (m_doneMs < 0)
            m_doneMs = nowMs;
        else if (nowMs - m_doneMs >= RestartMs)
            m_port.restart();
        return;
    }
    if (m_view.state == UpdateView::State::Loading)
        m_view.loaded = m_port.loaded();
    UpdatePort::Reply reply;
    if ((m_view.state != UpdateView::State::Looking && m_view.state != UpdateView::State::Loading) || !m_port.next(&reply))
        return;
    if (!reply.error.isEmpty())
        return fail(reply.error);
    if (!reply.network.isEmpty())
        return fail((m_view.state == UpdateView::State::Looking
                         ? OSC_TR("OsdUpdate", "The releases on GitHub cannot be reached: %1.")
                         : OSC_TR("OsdUpdate", "The download failed: %1. The firmware did not change.")).arg(reply.network));
    if (reply.status == 404)
        return fail(OSC_TR("OsdUpdate", "The latest release has no update for this device."));
    if (reply.status != 200)
        return fail(OSC_TR("OsdUpdate", "The server answered with code %1.").arg(reply.status));
    if (m_view.state == UpdateView::State::Loading)
        return to(UpdateView::State::Done);
    osc::Text error;
    if (!read(reply.body, &m_offer, &error))
        return fail(error);
    m_view.version = m_offer.version;
    m_view.size = m_offer.size;
    to(m_offer.version > m_version ? UpdateView::State::Found : UpdateView::State::Current);
}

} // namespace osd
