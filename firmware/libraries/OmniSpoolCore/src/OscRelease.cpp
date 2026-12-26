#include "OscRelease.h"

#include "OscOnline.h"
#include "OscStrings.h"

#include <string_view>

namespace osc::release {

namespace {

constexpr std::string_view Ending = ".bin";

bool isSecure(const std::string &address)
{
    return address.compare(0, 8, "https://") == 0;
}

// 1 to 2147483647, digits only
int number(const std::string &text)
{
    bool ok = false;
    const int n = text.find_first_not_of("0123456789") == std::string::npos ? toInt(text, &ok) : 0;
    return ok ? n : 0;
}

// http(s), a host, no spaces or control characters
bool isAddress(const std::string &text)
{
    if (!isSecure(text) && text.compare(0, 7, "http://") != 0)
        return false;
    for (const char c : text) {
        if (c <= ' ' || c > '~')
            return false;
    }
    const std::size_t from = text.find("://") + 3;
    const std::string place = text.substr(from, text.find_first_of("/?#", from) - from);
    const std::size_t colon = place.find(':');
    if (colon != std::string::npos) {
        const int port = number(place.substr(colon + 1));
        if (port < 1 || port > 65535)
            return false;
    }
    const std::string host = place.substr(0, colon);
    // No user name, no other letters
    return !host.empty()
        && host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_") == std::string::npos;
}

// Flat JSON object: number or text without escapes
std::string value(const Bytes &json, const std::string &key)
{
    const auto skip = [&json](std::size_t at) { return json.find_first_not_of(" \t\r\n", at); };
    const std::size_t at = json.find('"' + key + '"');
    std::size_t from = at == Bytes::npos ? at : skip(at + key.size() + 2);
    if (from == Bytes::npos || json[from] != ':' || (from = skip(from + 1)) == Bytes::npos)
        return {};
    const bool quoted = json[from] == '"';
    from += quoted;
    const std::size_t to = json.find_first_of(quoted ? "\"\\" : ",} \t\r\n", from);
    return to == Bytes::npos || json[to] == '\\' ? std::string() : json.substr(from, to - from);
}

} // namespace

std::string latest(const std::string &board)
{
    return ("https://github.com/DatHardie/OmniSpool/releases/latest/download/OmniSpool-" + board).append(Ending);
}

Text addressError(const std::string &address)
{
    const bool good = address.size() <= MaxAddress && isAddress(address) && address.size() > Ending.size()
        && address.compare(address.size() - Ending.size(), Ending.size(), Ending) == 0;
    return good ? Text() : onlineText(Online::BadAddress);
}

std::string description(const std::string &address)
{
    return address.substr(0, address.size() - Ending.size()) + ".json";
}

bool readOffer(const Bytes &file, const std::string &board, std::uint32_t room, Offer *offer, Text *error)
{
    *offer = {};
    const std::size_t start = file.find_first_not_of(" \t\r\n");
    if (start == Bytes::npos || file[start] != '{')
        return true; // e.g. a page that says "not found"
    const std::string made = value(file, "mcu"), hash = value(file, "sha256");
    offer->version = number(value(file, "fw"));
    offer->size = static_cast<std::uint32_t>(number(value(file, "size")));
    if (!made.empty() && made != board)
        *error = onlineText(Online::OtherBoard);
    else if (offer->size > room)
        *error = onlineText(Online::TooLarge);
    else if (!hash.empty() && (hash.size() != 64 || !fromHex(hash, &offer->sha256)))
        *error = onlineText(Online::Damaged);
    return error->isEmpty();
}

std::string next(const std::string &from, const std::string &to)
{
    const bool samePlace = to.size() > 1 && to[0] == '/' && to[1] != '/';
    const std::string address = samePlace ? from.substr(0, from.find_first_of("/?#", from.find("://") + 3)) + to : to;
    const bool good = address.size() <= 2000 && isAddress(address) && (isSecure(address) || !isSecure(from));
    return good ? address : std::string();
}

Text answerError(bool firmware, int status, const Text &network)
{
    if (!network.isEmpty())
        return onlineText(firmware ? Online::DownloadFailed : Online::NoServer).arg(network);
    if (status == 404)
        return onlineText(Online::NoFile);
    return status == 200 ? Text() : onlineText(Online::StatusCode).arg(status);
}

} // namespace osc::release
