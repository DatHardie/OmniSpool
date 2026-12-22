#include "OsdWifi.h"

#include <algorithm>
#include <utility>

namespace osd {

namespace {

constexpr const char *Record = "wifi";
constexpr std::uint8_t SsidField = 1, PasswordField = 2;
constexpr long long LeaveMs = 2000, JoinMs = 30000, AddressMs = 20000, SearchMs = 20000;
constexpr long long Pauses[] = {5000, 10000, 30000, 60000, 300000};

// wifi_err_reason_t, esp_wifi_types_generic.h
WifiView::Error errorOf(int reason)
{
    switch (reason) {
    case 15:  // 4-way handshake timeout
    case 202: // authentication failed
    case 204: // handshake timeout
        return WifiView::Error::Password;
    case 200: // no beacon any more
    case 201: // no access point found
    case 212: // too weak
        return WifiView::Error::NotFound;
    case 210: // no compatible security
    case 211: // below the threshold of join()
        return WifiView::Error::Protection;
    }
    return WifiView::Error::Refused;
}

} // namespace

Wifi::Wifi(Radio radio, Secrets secrets) : m_radio(std::move(radio)), m_secrets(std::move(secrets)) {}

void Wifi::begin(long long nowMs)
{
    m_hasRecord = m_secrets.has(Record);
    if (m_hasRecord)
        joinStored(nowMs);
}

void Wifi::joinStored(long long nowMs)
{
    osc::wipe(&m_password);
    WifiView view;
    view.found = std::move(m_view.found);
    view.searching = m_view.searching;
    view.searchWaits = m_view.searchWaits;
    view.searchFailed = m_view.searchFailed;
    view.stored = m_hasRecord;
    m_view = std::move(view);
    m_entered = m_known = false;
    m_rejoinAt = 0;
    m_pauses = 0;
    changed();
    if (!m_hasRecord)
        return;
    Secrets::Fields fields;
    m_view.secret = m_secrets.read(Record, &fields);
    for (const auto &field : fields) {
        if (field.first == SsidField)
            m_view.ssid = field.second;
        else if (field.first == PasswordField)
            m_password = field.second;
    }
    wipe(&fields);
    if (m_view.secret == Secrets::State::Ok && (m_view.ssid.empty() || m_view.ssid.size() > MaxSsid))
        m_view.secret = Secrets::State::Damaged;
    if (m_view.secret != Secrets::State::Ok)
        return fail(Error::Secret, 0, nowMs);
    run(Next::Join, nowMs);
}

void Wifi::join(const std::string &ssid, const std::string &password, long long nowMs)
{
    osc::wipe(&m_password);
    m_password.reserve(MaxPassword + 1); // no copies while it grows
    m_password = password;
    m_view.ssid = ssid;
    m_view.stored = false;
    m_view.askKey = false;
    m_view.secret = Secrets::State::Ok;
    m_entered = true;
    m_known = m_repeated = false;
    m_rejoinAt = 0;
    m_pauses = 0;
    m_view.state = State::Joining;
    m_view.error = Error::None;
    changed();
    leaveThen(Next::Join, nowMs);
}

// Join only after the old network's Lost
void Wifi::leaveThen(Next next, long long nowMs)
{
    m_view.address.clear();
    m_next = next;
    if (m_leaving)
        return;
    if (!m_busy)
        return run(std::exchange(m_next, Next::Nothing), nowMs);
    m_leaving = true;
    m_leaveEnd = nowMs + LeaveMs;
    m_radio.leave();
}

void Wifi::run(Next next, long long nowMs)
{
    switch (next) {
    case Next::Nothing:
        break;
    case Next::Join:
        m_view.state = State::Joining;
        m_view.error = Error::None;
        changed();
        if (!m_radio.start())
            return fail(Error::NoRadio, 0, nowMs);
        m_known = m_radio.join(m_view.ssid, m_password);
        if (!m_entered && m_known)
            osc::wipe(&m_password); // the driver has it
        return attempt(m_known, nowMs);
    case Next::Rejoin:
        return attempt(m_radio.rejoin(), nowMs);
    case Next::Stored:
        return joinStored(nowMs);
    }
}

void Wifi::attempt(bool started, long long nowMs)
{
    // Joining ends a search
    if (std::exchange(m_view.searching, false)) {
        m_view.searchWaits = true;
        changed();
    }
    m_rejoinAt = 0;
    m_busy = started;
    m_joined = false;
    m_joinEnd = nowMs + JoinMs;
    if (!started)
        lost(0, nowMs);
}

void Wifi::fail(Error error, int reason, long long nowMs)
{
    if (m_view.state != State::Failed || m_view.error != error || m_view.reason != reason) {
        m_view.state = State::Failed;
        m_view.error = error;
        m_view.reason = reason;
        m_view.address.clear();
        changed();
    }
    if (m_entered || error == Error::Secret)
        return;
    m_rejoinAt = nowMs + Pauses[m_pauses];
    m_pauses = std::min<int>(m_pauses + 1, std::size(Pauses) - 1);
}

void Wifi::lost(int reason, long long nowMs)
{
    m_busy = false;
    m_joinEnd = 0;
    if (m_entered && !std::exchange(m_repeated, true))
        return run(again(), nowMs); // once more, quietly
    fail(errorOf(reason), reason, nowMs);
}

void Wifi::event(const Radio::Event &event, long long nowMs)
{
    switch (event.kind) {
    case Radio::Event::Kind::Found:
    case Radio::Event::Kind::SearchFailed:
        if (!m_view.searching)
            return;
        m_view.searching = false;
        m_view.searchFailed = event.kind == Radio::Event::Kind::SearchFailed;
        m_view.found.clear();
        if (!m_view.searchFailed) {
            for (Network &network : m_radio.found()) {
                const auto same = std::find_if(m_view.found.begin(), m_view.found.end(), [&](const Network &n) {
                    return n.ssid == network.ssid && n.protection.empty() == network.protection.empty();
                });
                if (network.ssid.empty())
                    continue; // hidden
                if (same == m_view.found.end())
                    m_view.found.push_back(std::move(network));
                else if (same->rssi < network.rssi)
                    *same = std::move(network);
            }
            std::stable_sort(m_view.found.begin(), m_view.found.end(),
                             [](const Network &a, const Network &b) { return a.rssi > b.rssi; });
        }
        return changed();
    case Radio::Event::Kind::Lost:
        if (m_leaving) {
            m_leaving = m_busy = false;
            return run(std::exchange(m_next, Next::Nothing), nowMs);
        }
        if (m_busy)
            lost(event.reason, nowMs);
        return;
    case Radio::Event::Kind::Joined:
        if (!m_leaving && m_busy) {
            m_joined = true;
            m_joinEnd = nowMs + AddressMs;
        }
        return;
    case Radio::Event::Kind::Address:
        if (m_leaving || !m_busy)
            return;
        m_joinEnd = 0;
        m_pauses = 0;
        m_view.state = State::Connected;
        m_view.error = Error::None;
        m_view.address = event.address;
        changed();
        if (std::exchange(m_entered, false))
            store(false);
        return;
    case Radio::Event::Kind::AddressLost:
        if (m_view.state != State::Connected || m_leaving)
            return;
        fail(Error::NoAddress, 0, nowMs);
        return leaveThen(Next::Nothing, nowMs);
    }
}

void Wifi::tick(long long nowMs)
{
    Radio::Event e;
    while (m_radio.next(&e))
        event(e, nowMs);
    if (m_leaving && nowMs >= m_leaveEnd) {
        m_leaving = m_busy = false;
        run(std::exchange(m_next, Next::Nothing), nowMs);
    }
    if (m_view.searching && nowMs >= m_searchEnd) {
        m_view.searching = false;
        m_view.searchFailed = true;
        changed();
    }
    if (m_busy && !m_leaving && m_joinEnd && nowMs >= m_joinEnd) {
        m_joinEnd = 0;
        fail(m_joined ? Error::NoAddress : Error::Refused, 0, nowMs);
        leaveThen(Next::Nothing, nowMs);
    }
    if (canSearch() && !m_view.searching && m_view.searchWaits)
        startSearch(nowMs);
    if (m_rejoinAt && nowMs >= m_rejoinAt && !m_busy && !m_leaving && !m_view.searching)
        run(again(), nowMs);
}

void Wifi::search(long long nowMs)
{
    if (m_view.error == Error::Secret) // card inserted meanwhile?
        joinStored(nowMs);
    if (m_view.searching || m_view.searchWaits)
        return;
    m_view.found.clear();
    m_view.searchFailed = false;
    // The driver refuses to search while it joins
    if (!canSearch()) {
        m_view.searchWaits = true;
        return changed();
    }
    startSearch(nowMs);
}

bool Wifi::canSearch() const
{
    return !m_leaving && (!m_busy || m_view.state == State::Connected);
}

void Wifi::startSearch(long long nowMs)
{
    m_view.searchWaits = false;
    m_view.searching = m_radio.start() && m_radio.search();
    m_view.searchFailed = !m_view.searching;
    m_searchEnd = nowMs + SearchMs;
    changed();
}

void Wifi::retry(long long nowMs)
{
    if (m_view.state == State::Connected) {
        if (!m_view.stored)
            store(false);
    } else if (m_view.state == State::Failed) {
        m_repeated = false;
        if (m_known) {
            m_view.state = State::Joining;
            m_view.error = Error::None;
            changed();
            leaveThen(Next::Rejoin, nowMs);
        } else if (m_entered) {
            leaveThen(Next::Join, nowMs);
        } else {
            joinStored(nowMs);
        }
    }
}

void Wifi::cancel(long long nowMs)
{
    if (m_entered)
        leaveForStored(nowMs);
}

void Wifi::leaveForStored(long long nowMs)
{
    osc::wipe(&m_password);
    m_view.state = State::Off;
    m_view.error = Error::None;
    m_view.ssid.clear();
    m_view.stored = m_view.askKey = false;
    m_entered = m_known = false;
    m_rejoinAt = 0;
    changed();
    leaveThen(Next::Stored, nowMs);
}

void Wifi::store(bool createKey)
{
    Secrets::Fields fields; // built in place: no further copy
    fields.reserve(2);
    fields.emplace_back(SsidField, m_view.ssid);
    fields.emplace_back(PasswordField, m_password);
    const Secrets::State state = m_secrets.write(Record, fields, createKey);
    wipe(&fields);
    m_view.askKey = state == Secrets::State::NoKey && !createKey;
    m_view.secret = state;
    m_view.stored = state == Secrets::State::Ok;
    m_hasRecord = m_secrets.has(Record);
    if (m_view.stored)
        osc::wipe(&m_password);
    changed();
}

void Wifi::answerKey(bool create)
{
    if (!m_view.askKey)
        return;
    m_view.askKey = false;
    if (create)
        store(true);
    changed();
}

void Wifi::forget(long long nowMs)
{
    if (m_view.stored && m_secrets.erase(Record))
        m_hasRecord = false;
    leaveForStored(nowMs);
}

osc::Text wifiMessage(const WifiView &view)
{
    switch (view.error) {
    case WifiView::Error::None:
        break;
    case WifiView::Error::Password:
        return OSC_TR("OsdWifi", "The password is probably wrong. A weak signal can cause this too.");
    case WifiView::Error::NotFound:
        return OSC_TR("OsdWifi", "Network not found. It may be out of reach or use 5 GHz only.");
    case WifiView::Error::Protection:
        return OSC_TR("OsdWifi", "The network was found, but its protection does not match the entry.");
    case WifiView::Error::NoAddress:
        return OSC_TR("OsdWifi", "The network gave no address (DHCP).");
    case WifiView::Error::Refused:
        return OSC_TR("OsdWifi", "The connection failed (code %1).").arg(view.reason);
    case WifiView::Error::NoRadio:
        return OSC_TR("OsdWifi", "Wi-Fi did not start.");
    case WifiView::Error::Secret:
        if (view.secret == Secrets::State::NoCard)
            return OSC_TR("OsdWifi", "The saved password needs the microSD card with its key. Insert the card and "
                                     "try again.");
        return Secrets::text(view.secret);
    }
    if (view.state != WifiView::State::Connected || view.stored)
        return {};
    // Connected, but not stored
    if (view.secret == Secrets::State::NoKey)
        return OSC_TR("OsdWifi", "The password is not saved; it is needed again after the next start.");
    if (view.secret == Secrets::State::Newer)
        return OSC_TR("OsdWifi", "Not saved: the key file %1 is from a newer firmware.").arg(Secrets::KeyPath);
    return Secrets::text(view.secret);
}

int signalBars(int rssi)
{
    // Steps chosen by us
    return rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : rssi >= -85 ? 1 : 0;
}

std::string shownName(const std::string &ssid)
{
    std::string shown;
    for (std::size_t i = 0; i < ssid.size();) {
        const auto at = [&ssid](std::size_t k) {
            return k < ssid.size() ? static_cast<unsigned char>(ssid[k]) : 0u;
        };
        const unsigned lead = at(i);
        const std::size_t size = lead < 0x80 ? 1 : lead >= 0xC2 && lead < 0xE0 ? 2 : (lead & 0xF0) == 0xE0 ? 3
            : lead >= 0xF0 && lead < 0xF5 ? 4 : 0;
        bool good = size > 0 && lead >= 0x20 && lead != 0x7F;
        for (std::size_t k = 1; k < size; ++k)
            good = good && (at(i + k) & 0xC0) == 0x80;
        const unsigned second = at(i + 1);
        good = good
            && !(lead == 0xC2 && second < 0xA0)   // C1 controls
            && !(lead == 0xE0 && second < 0xA0)   // overlong
            && !(lead == 0xED && second >= 0xA0)  // surrogates
            && !(lead == 0xF0 && second < 0x90)   // overlong
            && !(lead == 0xF4 && second >= 0x90); // beyond U+10FFFF
        shown += good ? ssid.substr(i, size) : "?";
        i += good ? size : 1;
    }
    return shown;
}

} // namespace osd
