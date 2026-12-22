#include "OscPasswordExport.h"

#include "OscStrings.h"

#include <algorithm>

namespace osc::pwexport {

namespace {

constexpr const char *Format = "omnispool-ntag-passwords-encrypted";
constexpr const char *Kdf = "argon2id13";
constexpr const char *Alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

} // namespace

State readFile(const JsonObject &json, std::uint32_t maxMemory, File *file)
{
    if (stringAt(json, "format") != Format || intAt(json, "version") != 1 || stringAt(json, "kdf") != Kdf)
        return State::Foreign;
    File f;
    const int memory = intAt(json, "memlimit");
    f.cost = {intAt(json, "opslimit"), static_cast<std::uint32_t>(std::max(memory, 0))};
    if (f.cost.passes < 1 || f.cost.passes > MaxPasses || f.cost.memory < 8192 || f.cost.memory > MaxMemory
        || !fromBase64(stringAt(json, "salt"), &f.salt) || !fromBase64(stringAt(json, "nonce"), &f.nonce)
        || !fromBase64(stringAt(json, "ciphertext"), &f.cipher) || f.salt.size() != SaltBytes
        || f.nonce.size() != NonceBytes || f.cipher.size() < TagBytes)
        return State::Damaged;
    if (f.cost.memory > maxMemory)
        return State::TooMuchMemory;
    *file = std::move(f);
    return State::Ok;
}

std::string fileText(const File &file)
{
    return compactJson({{"format", jsonString(Format)},
                        {"version", jsonNumber(1)},
                        {"kdf", jsonString(Kdf)},
                        {"opslimit", jsonNumber(file.cost.passes)},
                        {"memlimit", jsonNumber(file.cost.memory)},
                        {"salt", jsonString(toBase64(file.salt))},
                        {"nonce", jsonString(toBase64(file.nonce))},
                        {"ciphertext", jsonString(toBase64(file.cipher))}})
        + '\n';
}

void wipe(Content *content)
{
    for (Password &p : content->passwords) {
        osc::wipe(&p.pwd);
        osc::wipe(&p.pack);
    }
    *content = {};
}

std::string contentText(const Content &content)
{
    // No reallocation: it would leave copies
    size_t size = 128;
    for (const Password &p : content.passwords)
        size += 6 * p.name.size() + 48;
    for (const Links *links : {&content.linked, &content.pending}) {
        for (const auto &[uid, name] : *links)
            size += uid.size() + 6 * name.size() + 8;
    }
    std::string out;
    out.reserve(size);
    const auto list = [&out](const auto &items, const auto &write) {
        bool first = true;
        for (const auto &item : items) {
            if (!first)
                out += ',';
            first = false;
            write(item);
        }
    };
    out += R"({"format":"omnispool-ntag-passwords","passwords":[)";
    list(content.passwords, [&out](const Password &p) {
        out += "{\"name\":" + jsonQuoted(p.name) + ",\"pack\":\"";
        out += toHex(p.pack);
        out += "\",\"pwd\":\"";
        out += toHex(p.pwd);
        out += "\"}";
    });
    out += ']';
    if (!content.pending.empty()) {
        std::vector<std::pair<std::string, std::vector<std::string>>> tags;
        for (const auto &[uid, name] : content.pending) {
            const std::string &wanted = uid;
            const auto tag = std::find_if(tags.begin(), tags.end(), [&](const auto &t) { return t.first == wanted; });
            if (tag == tags.end())
                tags.push_back({uid, {name}});
            else
                tag->second.push_back(name);
        }
        out += ",\"pending\":{";
        list(tags, [&](const auto &tag) {
            out += jsonQuoted(tag.first) + ":[";
            list(tag.second, [&out](const std::string &name) { out += jsonQuoted(name); });
            out += ']';
        });
        out += '}';
    }
    out += ",\"uids\":{";
    list(content.linked, [&out](const auto &link) { out += jsonQuoted(link.first) + ':' + jsonQuoted(link.second); });
    out += "},\"version\":1}";
    return out; // moved, not copied
}

bool isDevicePassphrase(const std::string &text)
{
    return text.size() >= MinDevicePassphrase && text.size() <= MaxDevicePassphrase
        && std::all_of(text.begin(), text.end(), [](char c) { return c >= ' ' && c <= '~'; });
}

bool isDeviceName(const std::string &name)
{
    return !name.empty() && name.size() <= MaxDeviceName && isUtf8(name) && trimmed(name) == name
        && std::none_of(name.begin(), name.end(),
                        [](char c) { return static_cast<unsigned char>(c) < ' ' || c == '\x7F'; });
}

std::string uniqueName(const std::string &name, const std::vector<std::string> &taken)
{
    std::string candidate = name;
    for (int i = 2; std::find(taken.begin(), taken.end(), candidate) != taken.end(); ++i)
        candidate = name + " (" + std::to_string(i) + ')';
    return candidate;
}

std::string toBase64(const Bytes &bytes)
{
    std::string out;
    out.reserve((bytes.size() + 2) / 3 * 4);
    for (size_t i = 0; i < bytes.size(); i += 3) {
        std::uint32_t bits = 0;
        for (size_t k = 0; k < 3; ++k)
            bits = bits << 8 | (i + k < bytes.size() ? static_cast<unsigned char>(bytes[i + k]) : 0);
        for (size_t k = 0; k < 4; ++k)
            out += k > bytes.size() - i ? '=' : Alphabet[bits >> (18 - 6 * k) & 0x3F];
    }
    return out;
}

bool fromBase64(const std::string &text, Bytes *out)
{
    if (text.size() % 4 != 0)
        return false;
    const std::string_view alphabet(Alphabet);
    const size_t end = text.find('=');
    const size_t digits = std::min(end, text.size());
    if (text.size() - digits > 2 || text.find_first_not_of('=', digits) != std::string::npos)
        return false;
    Bytes bytes;
    bytes.reserve(text.size() / 4 * 3);
    std::uint32_t bits = 0;
    int count = 0;
    for (size_t i = 0; i < digits; ++i) {
        const size_t value = alphabet.find(text[i]);
        if (value == std::string_view::npos)
            return false;
        bits = bits << 6 | static_cast<std::uint32_t>(value);
        count += 6;
        if (count >= 8) {
            count -= 8;
            bytes += static_cast<char>(bits >> count);
            bits &= (1u << count) - 1;
        }
    }
    if (bits != 0) // not zero: another text for the same bytes
        return false;
    *out = std::move(bytes);
    return true;
}

} // namespace osc::pwexport
