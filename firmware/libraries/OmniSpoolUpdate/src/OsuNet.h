#ifndef OSU_NET_H
#define OSU_NET_H

#include "OsuStore.h"

#if defined(OSU_WIFI)
#include <Arduino.h>

#include <cstdint>
#include <functional>
#include <string>

// The reader in the network: DNS-SD and one app at a time
// The app sends the same lines as over USB, not encrypted
namespace osu::net {

struct Board
{
    std::string mcu, board; // as the reader names them; board may be empty
    int firmware = 0, protocol = 0;
    std::size_t lineBytes = 0; // longest request
    std::function<void(bool)> used; // an app came or left
};

// Collects a reply: one packet per line
class Port : public Stream
{
public:
    int available() override;
    int read() override;
    int peek() override;
    std::size_t write(std::uint8_t byte) override;
    std::size_t write(const std::uint8_t *data, std::size_t size) override;
    using Print::write;
    void flush() override;
};
Port &port();
bool isConnected(); // the app is still there
// For its requests; null: no app
char *lineBuffer();

void begin(Board board);
// In every loop(); joined: the board has an address
// true: a new app, it wants the first line
bool tick(bool joined);
void end(); // before a restart or without a network

// Name in the network, same as DHCP and DNS-SD
std::string name();
bool isProtected();
// not set: everyone may come in; false: not saved
bool protect(const osc::access::Access &access);

// The app has to prove the key first
bool needsLogin();
// New nonce for every try
struct Challenge
{
    osc::Bytes salt, nonce;
    std::uint32_t rounds = 0;
};
Challenge challenge();
bool login(const osc::Bytes &proof);

} // namespace osu::net
#endif

#endif // OSU_NET_H
