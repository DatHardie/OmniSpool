#include "OscRelease.h"

#include "OscOnline.h"
#include "OscStrings.h"

#include <string_view>

namespace osc::release {

namespace {

constexpr std::string_view Format = "omnispool-update/1", Signature = "signature=";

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

// Line "key=value"; empty: missing or twice
std::string value(const Bytes &text, const std::string &key)
{
    const std::string start = "\n" + key + "=";
    const std::size_t at = text.find(start);
    if (at == std::string::npos || text.find(start, at + 1) != std::string::npos)
        return {};
    const std::size_t from = at + start.size();
    return text.substr(from, text.find('\n', from) - from);
}

// 1 to 2147483647, digits only
int number(const std::string &text)
{
    bool ok = false;
    const int n = text.find_first_not_of("0123456789") == std::string::npos ? toInt(text, &ok) : 0;
    return ok ? n : 0;
}

} // namespace

std::string description(const std::string &base, const std::string &board)
{
    return base + "OmniSpool-" + board + ".ota";
}

std::string firmware(const std::string &base, const std::string &board)
{
    return base + "OmniSpool-" + board + ".ota.bin";
}

bool readOffer(const Bytes &file, const std::string &board, std::uint32_t room, const IsGenuine &isGenuine, Offer *offer,
               Text *error)
{
    // The last line signs all lines before it
    const std::size_t at = file.rfind("\n" + std::string(Signature));
    const Bytes text = at == Bytes::npos ? Bytes() : file.substr(0, at + 1);
    std::string code = at == Bytes::npos ? std::string() : file.substr(text.size() + Signature.size());
    if (!code.empty() && code.back() == '\n')
        code.pop_back();
    Bytes signature;
    // Nothing of it is used before this
    if (code.size() != 128 || !fromHex(code, &signature) || !isGenuine(signature, text)) {
        *error = onlineText(Online::NotGenuine);
        return false;
    }
    if (text.compare(0, Format.size() + 1, std::string(Format) + "\n") != 0) {
        *error = onlineText(Online::NewerFormat);
        return false;
    }
    offer->version = number(value(text, "fw"));
    offer->size = static_cast<std::uint32_t>(number(value(text, "size")));
    const std::string hash = value(text, "sha256");
    if (value(text, "board") != board || offer->version < 1 || offer->size < 1 || hash.size() != 64
        || !fromHex(hash, &offer->sha256)) {
        *error = onlineText(Online::OtherBoard);
        return false;
    }
    if (offer->size > room) {
        *error = onlineText(Online::TooLarge);
        return false;
    }
    return true;
}

bool mayFollow(const std::string &base, const std::string &url)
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

Text answerError(bool firmware, int status, const Text &network)
{
    if (!network.isEmpty())
        return onlineText(firmware ? Online::DownloadFailed : Online::NoReleases).arg(network);
    if (status == 404)
        return onlineText(Online::NoUpdate);
    return status == 200 ? Text() : onlineText(Online::StatusCode).arg(status);
}

} // namespace osc::release
