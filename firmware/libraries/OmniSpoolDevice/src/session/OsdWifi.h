#ifndef OSD_WIFI_H
#define OSD_WIFI_H

#include "OsdSecrets.h"

#include <OmniSpoolCore.h>

#include <functional>
#include <string>
#include <vector>

namespace osd {

struct Network
{
    std::string ssid;       // raw bytes, up to 32
    std::string protection; // "WPA2"; empty: open
    int rssi = 0;           // dBm
};

// Wi-Fi station by the port; calls never wait
struct Radio
{
    struct Event
    {
        enum class Kind { Found, SearchFailed, Joined, Address, AddressLost, Lost };
        Kind kind = Kind::Lost;
        int reason = 0;      // Lost: code of the driver
        std::string address; // Address
    };
    std::function<bool()> start; // again: no effect
    std::function<bool()> search;
    std::function<std::vector<Network>()> found; // networks this device can join
    std::function<bool(const std::string &ssid, const std::string &password)> join;
    std::function<bool()> rejoin; // the last one
    std::function<void()> leave;  // ends with Lost
    std::function<bool(Event *)> next;
};

struct WifiView
{
    enum class State { Off, Joining, Connected, Failed };
    enum class Error { None, Password, NotFound, Protection, NoAddress, Refused, NoRadio, Secret };

    State state = State::Off;
    Error error = Error::None; // of Failed
    int reason = 0;            // of Refused
    std::string ssid;          // empty: not known without the card
    std::string address;       // of Connected
    bool stored = false;       // the device has this network
    // Why it could not be read or stored
    Secrets::State secret = Secrets::State::Ok;
    bool askKey = false; // create a key? answerKey()
    bool searching = false, searchFailed = false;
    bool searchWaits = false; // starts after the attempt
    std::vector<Network> found; // strongest first
};

// Joins the stored network or an entered one
// No input, output or clock of its own
class Wifi
{
public:
    static constexpr std::size_t MaxSsid = 32, MinPassword = 8, MaxPassword = 63;

    Wifi(Radio radio, Secrets secrets);

    const WifiView &view() const { return m_view; }
    unsigned revision() const { return m_revision; } // changes with the view
    Storage::State card() const { return m_secrets.card(); }
    bool entered() const { return m_entered; } // cancel() ends the attempt
    bool hasRecord() const { return m_hasRecord; }

    void begin(long long nowMs); // the stored network
    void tick(long long nowMs);
    void search(long long nowMs);
    void join(const std::string &ssid, const std::string &password, long long nowMs);
    // Again: join, read the key or store
    void retry(long long nowMs);
    // A new network: back to the stored one
    void cancel(long long nowMs);
    void answerKey(bool create);
    void forget(long long nowMs);

private:
    using State = WifiView::State;
    using Error = WifiView::Error;
    enum class Next { Nothing, Join, Rejoin, Stored };

    void event(const Radio::Event &event, long long nowMs);
    void lost(int reason, long long nowMs);
    void fail(Error error, int reason, long long nowMs);
    void leaveThen(Next next, long long nowMs);
    void run(Next next, long long nowMs);
    void joinStored(long long nowMs);
    void leaveForStored(long long nowMs);
    void attempt(bool started, long long nowMs);
    Next again() const { return m_known ? Next::Rejoin : Next::Join; }
    bool canSearch() const;
    void startSearch(long long nowMs);
    void store(bool createKey);
    void changed() { ++m_revision; }

    Radio m_radio;
    Secrets m_secrets;
    WifiView m_view;
    unsigned m_revision = 0;
    std::string m_password;    // until stored or known
    bool m_hasRecord = false;  // maybe of another network
    bool m_entered = false;    // not connected since join()
    bool m_repeated = false;   // the second try of join()
    bool m_known = false;      // the radio can rejoin()
    bool m_busy = false;       // Lost will come
    bool m_joined = false;     // waits for the address
    bool m_leaving = false;    // wait for that Lost
    Next m_next = Next::Nothing;
    long long m_leaveEnd = 0, m_joinEnd = 0, m_searchEnd = 0;
    long long m_rejoinAt = 0; // 0: no further attempt
    int m_pauses = 0;
};

osc::Text wifiMessage(const WifiView &view);
int signalBars(int rssi); // 0 to 4
// For the screen: valid UTF-8 without control characters
std::string shownName(const std::string &ssid);

} // namespace osd

#endif // OSD_WIFI_H
