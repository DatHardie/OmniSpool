#include "OscOnline.h"

namespace osc {

Text onlineText(Online what)
{
    switch (what) {
    case Online::NotConnected:
        return OSC_TR("OsdUpdate", "No Wi-Fi connection.");
    case Online::WrongPassword:
        return OSC_TR("OsdWifi", "The password is probably wrong. A weak signal can cause this too.");
    case Online::NoSuchNetwork:
        return OSC_TR("OsdWifi", "Network not found. It may be out of reach or use 5 GHz only.");
    case Online::OtherProtection:
        return OSC_TR("OsdWifi", "The network was found, but its protection does not match the entry.");
    case Online::NoAddress:
        return OSC_TR("OsdWifi", "The network gave no address (DHCP).");
    case Online::Full:
        return OSC_TR("OsdWifi", "The router accepts no more devices.");
    case Online::Refused:
        return OSC_TR("OsdWifi", "The connection failed. Try again closer to the router.");
    case Online::NotStarted:
        return OSC_TR("OsdWifi", "Wi-Fi did not start.");
    case Online::NotSaved:
        return OSC_TR("Online", "The network could not be saved in the flash memory of the reader.");
    case Online::BadName:
        return OSC_TR("OsdWifi", "The name of the network must have 1 to 32 bytes.");
    case Online::BadPassword:
        return OSC_TR("OsdWifi", "The password must have 8 to 63 characters, or none for an open network.");
    case Online::HostNotFound:
        return OSC_TR("OsdHttp", "host not found");
    case Online::NotReachable:
        return OSC_TR("OsdHttp", "computer not reachable");
    case Online::NotEncrypted:
        return OSC_TR("OsdHttp", "no encrypted connection (code %1)");
    case Online::TimedOut:
        return OSC_TR("OsdHttp", "no answer within %1 seconds");
    case Online::NoAnswer:
        return OSC_TR("OsdHttp", "no answer");
    case Online::NoMemory:
        return OSC_TR("OsdHttp", "out of memory");
    case Online::Lost:
        return OSC_TR("OsdHttp", "connection lost");
    case Online::SentOn:
        return OSC_TR("OsdHttp", "the server sends the download on too often or to an unsafe address");
    case Online::BadAddress:
        return OSC_TR("OsdUpdate", "The address must start with http:// or https://, end with .bin and have at most 200 "
                                   "characters, without spaces, special letters or a user name.");
    case Online::NoServer:
        return OSC_TR("OsdUpdate", "The address cannot be reached: %1.");
    case Online::DownloadFailed:
        return OSC_TR("OsdUpdate", "The download failed: %1. The firmware did not change.");
    case Online::StatusCode:
        return OSC_TR("OsdUpdate", "The server answered with code %1.");
    case Online::NoFile:
        return OSC_TR("OsdUpdate", "There is no firmware at this address.");
    case Online::NoSize:
        return OSC_TR("OsdUpdate", "The server does not tell the size of the file.");
    case Online::OtherVersion:
        return OSC_TR("OsdUpdate", "The address has another version now. Nothing was changed.");
    case Online::OtherBoard:
        return OSC_TR("OsdUpdate", "The update is not for this device.");
    case Online::TooLarge:
        return OSC_TR("OsdUpdate", "The update is too large for this device.");
    case Online::NoRoom:
        return OSC_TR("OsdUpdate", "The flash memory does not accept the update.");
    case Online::NeedsReset:
        return OSC_TR("OsdUpdate", "Press RST or unplug the board once, then try again.");
    case Online::WriteFailed:
        return OSC_TR("OsdUpdate", "Writing the update failed. The firmware did not change.");
    case Online::Damaged:
        return OSC_TR("OsdUpdate", "The download is damaged. The firmware did not change.");
    case Online::NotUsable:
        return OSC_TR("OsdUpdate", "The update is not usable. The firmware did not change.");
    case Online::Count:
        break;
    }
    return {};
}

Text onlineText(const std::string &english)
{
    const std::string marker = "%1";
    for (int i = 0; i < static_cast<int>(Online::Count); ++i) {
        Text text = onlineText(static_cast<Online>(i));
        const std::string source = text.source();
        const std::size_t at = source.find(marker);
        if (at == std::string::npos) {
            if (source == english)
                return text;
            continue;
        }
        const std::string end = source.substr(at + marker.size());
        if (english.size() > at + end.size() && english.compare(0, at, source, 0, at) == 0
            && english.compare(english.size() - end.size(), end.size(), end) == 0)
            return std::move(text).arg(onlineText(english.substr(at, english.size() - at - end.size())));
    }
    return Text("", "%1").arg(english);
}

Online wifiIssue(int reason)
{
    switch (reason) {
    case 15:  // 4-way handshake timeout
    case 202: // authentication failed
    case 204: // handshake timeout
        return Online::WrongPassword;
    case 200: // no beacon any more
    case 201: // no access point found
    case 212: // too weak
        return Online::NoSuchNetwork;
    case 5: // too many stations
        return Online::Full;
    case 18: // group cipher
    case 19: // pairwise cipher
    case 20: // key management
    case 23: // company network (802.1X)
    case 24: // cipher rejected
    case 29: // cipher or key management
    case 210: // no compatible security
    case 211: // below the threshold of the request
        return Online::OtherProtection;
    }
    return Online::Refused;
}

Text wifiEntryError(const std::string &ssid, const std::string &password)
{
    if (ssid.empty() || ssid.size() > MaxSsid)
        return onlineText(Online::BadName);
    if (!password.empty() && (password.size() < MinWifiPassword || password.size() > MaxWifiPassword))
        return onlineText(Online::BadPassword);
    return {};
}

} // namespace osc
