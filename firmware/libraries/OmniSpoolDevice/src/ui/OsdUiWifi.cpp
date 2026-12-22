#include "OsdUi.h"
#include "OsdWidgets.h"

#include <algorithm>
#include <iterator>
#include <utility>

// Pages of the Wi-Fi settings
namespace osd::ui {

namespace {

using texts::render;
using State = WifiView::State;

std::string stateText(State state)
{
    switch (state) {
    case State::Off:
        break;
    case State::Joining:
        return render(OSC_TR("OsdUi", "Connecting ..."));
    case State::Connected:
        return render(OSC_TR("OsdUi", "Connected"));
    case State::Failed:
        return render(OSC_TR("OsdUi", "No connection"));
    }
    return render(OSC_TR("OsdUi", "not set up"));
}

// The name is encrypted, too
std::string nameOf(const WifiView &view)
{
    return view.ssid.empty() ? render(OSC_TR("OsdUi", "Saved network")) : shownName(view.ssid);
}

osc::Question keyQuestion()
{
    osc::Question q;
    q.title = OSC_TR("OsdUi", "Save this network?");
    //: %1 = file on the microSD card
    q.text = OSC_TR("OsdUi", "Name and password are encrypted with a new key. The key is saved on the microSD "
                             "card: %1. Copy this file to a safe place; without it, saved passwords are lost.\n\n"
                             "Without the card, the device does not connect after a restart. Anyone who has the "
                             "device and the card can read the password.").arg(Secrets::KeyPath);
    return q;
}

} // namespace

std::string Ui::wifiSetting() const
{
    const WifiView &view = m_hooks.wifi->view();
    return view.state == State::Connected ? nameOf(view) : stateText(view.state);
}

void Ui::wifiSymbol()
{
    if (!m_hooks.wifi || m_hooks.wifi->view().state == State::Off)
        return;
    const State state = m_hooks.wifi->view().state;
    label(m_status, 292, 4, 0, LV_SYMBOL_WIFI, Size::Small,
          state == State::Connected ? color::Muted : state == State::Joining ? color::Disabled : color::Warning);
}

void Ui::wifiChanged()
{
    m_wifiRevision = m_hooks.wifi->revision();
    fillStatusBar();
    if (m_process)
        return;
    if (m_page == Page::Wifi)
        showNetworks();
    else if (m_page == Page::WifiNetwork || m_page == Page::Settings)
        m_stale = true;
}

// ---- List of networks

void Ui::openWifi()
{
    osc::wipe(&m_text); // maybe a password
    m_network = {};
    m_hooks.wifi->search(m_hooks.now());
    open(Page::Wifi);
}

void Ui::wifiScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Wi-Fi")), [this] { open(Page::Settings); });
    m_refresh = box(m_screen, 264, 28, 56, 56, color::Background);
    lv_obj_center(label(m_refresh, 0, 0, 0, LV_SYMBOL_REFRESH, Size::Large, color::Text));
    tapped(m_refresh, [this] { m_hooks.wifi->search(m_hooks.now()); });
    m_count = line(m_screen, 16, 92, 288, "", Size::Small, color::Muted);
    const auto fill = [this](int index, List::Row *r) {
        const WifiView &view = m_hooks.wifi->view();
        const int network = index - (m_current ? 1 : 0);
        if (network < 0) {
            r->name = nameOf(view);
            r->detail = stateText(view.state);
            r->selected = view.state == State::Connected;
        } else if (network < static_cast<int>(m_networks.size())) {
            const Network &n = m_networks[static_cast<size_t>(network)];
            r->name = shownName(n.ssid);
            r->detail = n.protection.empty() ? render(OSC_TR("OsdUi", "open")) : n.protection;
            r->bars = signalBars(n.rssi);
        } else {
            r->name = render(OSC_TR("OsdUi", "Hidden network ..."));
        }
    };
    const auto taps = [this](int index) {
        const int network = index - (m_current ? 1 : 0);
        if (network < 0)
            m_pending = [this] { open(Page::WifiNetwork); };
        else if (network < static_cast<int>(m_networks.size()))
            m_pending = [this, n = m_networks[static_cast<size_t>(network)]] { pickNetwork(n); };
        else
            m_pending = [this] { openInput(Page::WifiName, {}, Keys::Layout::Letters); };
    };
    m_list = std::make_unique<List>(m_screen, 116, 364, fill, taps, true);
    showNetworks();
}

void Ui::showNetworks()
{
    const WifiView &view = m_hooks.wifi->view();
    m_current = view.state != State::Off;
    m_networks.clear();
    std::copy_if(view.found.begin(), view.found.end(), std::back_inserter(m_networks),
                 [&view](const Network &n) { return n.ssid != view.ssid; });
    const bool searching = view.searching || view.searchWaits;
    lv_obj_set_hidden(m_refresh, searching);
    const osc::Text count = searching ? OSC_TR("OsdUi", "Searching for networks ...")
        : view.searchFailed ? OSC_TR("OsdUi", "The search failed.")
                            : OSC_TR("OsdUi", "Networks: %1 · 2.4 GHz, WPA2/WPA3")
                                  .arg(static_cast<int>(view.found.size()));
    lv_label_set_text(m_count, render(count).c_str());
    m_list->setCount(static_cast<int>(m_networks.size()) + (m_current ? 2 : 1), m_list->scrollY());
}

void Ui::pickNetwork(const Network &network)
{
    m_network = network;
    m_hidden = false;
    if (!network.protection.empty())
        return openPassword(false);
    m_hooks.wifi->join(network.ssid, {}, m_hooks.now());
    open(Page::WifiNetwork);
}

// ---- Name and password

void Ui::wifiNameScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Wi-Fi")), [this] { open(Page::Wifi); });
    field(92, 296, render(OSC_TR("OsdUi", "Network name")), {});
    keys(Wifi::MaxSsid, [this] { return !m_text.empty() && m_text.size() <= Wifi::MaxSsid; }, [this] {
        m_network = {m_text, {}, 0};
        m_hidden = true;
        openPassword(false);
    });
}

// keep: the password entered before
void Ui::openPassword(bool keep)
{
    m_cardReady = m_hooks.wifi->card() == Storage::State::Ready;
    m_visible = false;
    if (!keep)
        osc::wipe(&m_text);
    m_text.reserve(Wifi::MaxPassword + 1); // no copies while it grows
    openInput(Page::WifiPassword, std::move(m_text), Keys::Layout::Letters);
}

void Ui::wifiPasswordScreen()
{
    statusBar();
    header(shownName(m_network.ssid), [this] {
        osc::wipe(&m_text);
        m_network = {};
        m_hooks.wifi->cancel(m_hooks.now()); // failed: back to the stored one
        open(Page::Wifi);
    }, m_hidden ? render(OSC_TR("OsdUi", "Hidden network")) : m_network.protection);
    field(92, 240, render(OSC_TR("OsdUi", "Password")), {});
    lv_obj_t *eye = box(m_screen, 260, 92, 48, 48, color::Raised, 10);
    lv_obj_t *icon = label(eye, 0, 0, 0, m_visible ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN, Size::Medium, color::Text);
    lv_obj_center(icon);
    // In place: the keys keep their state
    m_actions.push_back([this, icon] {
        m_visible = !m_visible;
        lv_label_set_text(icon, m_visible ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN);
        updateField();
    });
    onClick(
        eye, [](lv_event_t *e) { (*static_cast<Action *>(lv_event_get_user_data(e)))(); }, &m_actions.back());
    const osc::Text hint = !m_cardReady
        ? OSC_TR("OsdUi", "No usable microSD card: the password is kept only until the next start.")
        : m_hidden ? OSC_TR("OsdUi", "8 to 63 characters, empty for an open network")
                   : OSC_TR("OsdUi", "8 to 63 characters");
    label(m_screen, 16, 150, 288, render(hint), Size::Small, m_cardReady ? color::Muted : color::Warning);
    const auto valid = [this] {
        return (m_hidden && m_text.empty()) || (m_text.size() >= Wifi::MinPassword && m_text.size() <= Wifi::MaxPassword);
    };
    keys(Wifi::MaxPassword, valid, [this] {
        m_hooks.wifi->join(m_network.ssid, m_text, m_hooks.now());
        open(Page::WifiNetwork);
    });
}

// ---- One network

void Ui::wifiNetworkScreen()
{
    Wifi &wifi = *m_hooks.wifi;
    const WifiView &view = wifi.view();
    const auto now = [this] { return m_hooks.now(); };
    if (view.askKey)
        return questionScreen(keyQuestion(), [this](bool yes) {
            m_network.ssid = m_hooks.wifi->view().ssid; // just answered, see below
            m_hooks.wifi->answerKey(yes);
        });
    if (view.state == State::Off) // forgotten meanwhile
        return openWifi();
    const bool connected = view.state == State::Connected, joining = view.state == State::Joining;
    if (connected)
        osc::wipe(&m_text);
    // Ends an attempt with a new network
    const Action back = [this, now] {
        m_hooks.wifi->cancel(now());
        openWifi();
    };
    statusBar();
    header(render(OSC_TR("OsdUi", "Wi-Fi")), back);
    emblem(88, connected ? Tone::Good : joining ? Tone::Neutral : Tone::Warning,
           connected ? LV_SYMBOL_OK : joining ? LV_SYMBOL_WIFI : LV_SYMBOL_WARNING, stateText(view.state));
    lv_obj_t *name = line(m_screen, 16, 228, 288, nameOf(view), Size::Medium, color::Muted);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    std::string text = view.address;
    const std::string message = render(wifiMessage(view));
    if (!message.empty())
        text += (text.empty() ? "" : "\n") + message;
    lv_obj_t *area = scrollArea(m_screen, 12, 256, 304, 78);
    lv_obj_set_style_text_align(label(area, 4, 0, 288, text, Size::Small, color::Text), LV_TEXT_ALIGN_CENTER, 0);
    // From the list only: no accidental second tap
    if (m_network.ssid != view.ssid) {
        lv_obj_t *forget = button(m_screen, 12, 340, 296, 56, render(OSC_TR("OsdUi", "Forget network")), color::Raised);
        tapped(forget, [this, now] {
            m_hooks.wifi->forget(now());
            openWifi();
        });
    }
    const Action again = [this, now] { m_hooks.wifi->retry(now()); };
    if (joining) {
        actionButton(0, 1, render(wifi.entered() ? OSC_TR("OsdUi", "Cancel") : OSC_TR("OsdUi", "Back")), color::Raised,
                     back);
    } else if (connected) {
        actionButton(0, view.stored ? 1 : 2, "OK", view.stored ? color::Primary : color::Raised,
                     [this] { open(Page::Settings); });
        if (!view.stored)
            actionButton(1, 2, render(OSC_TR("OsdUi", "Save")), color::Primary, again);
    } else {
        actionButton(0, 2, render(OSC_TR("OsdUi", "Back")), color::Raised, back);
        if (view.error == WifiView::Error::Password || view.error == WifiView::Error::Protection)
            actionButton(1, 2, render(OSC_TR("OsdUi", "Enter password")), color::Primary, [this] { enterAgain(); });
        else
            actionButton(1, 2, render(OSC_TR("OsdUi", "Try again")), color::Primary, again);
    }
}

void Ui::enterAgain()
{
    const WifiView &view = m_hooks.wifi->view();
    if (m_network.ssid == view.ssid)
        return openPassword(true);
    const auto found = std::find_if(view.found.begin(), view.found.end(),
                                    [&view](const Network &n) { return n.ssid == view.ssid; });
    if (found != view.found.end())
        return pickNetwork(*found);
    m_network = {view.ssid, {}, 0};
    m_hidden = view.error == WifiView::Error::Protection; // maybe open now
    openPassword(false);
}

} // namespace osd::ui
