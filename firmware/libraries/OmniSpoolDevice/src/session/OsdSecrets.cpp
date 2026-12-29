#include "OsdSecrets.h"

#include <algorithm>
#include <cstring>

namespace osd {

namespace {

constexpr std::size_t KeyBytes = 32, NonceBytes = 24, IdBytes = 8, TagBytes = 16;
constexpr std::size_t HeadBytes = 1 + IdBytes; // version, key ID
constexpr std::size_t PadBytes = 64;           // hides the length
constexpr std::size_t MaxPlain = 4096, MaxKeyFile = 1024;
constexpr char Version = 1;
constexpr const char *FirstLine = "OmniSpool device key ";

// Binds name, version and key ID
osc::Bytes adOf(const char *name, const osc::Bytes &head)
{
    osc::Bytes ad = "omnispool-device-secret/1";
    ad += '\0';
    ad += name;
    ad += '\0';
    return ad + head;
}

Secrets::State pack(const Secrets::Fields &fields, osc::Bytes *plain)
{
    std::size_t size = 0;
    for (const auto &field : fields) {
        if (field.first == 0)
            return Secrets::State::NotStored;
        if (field.second.size() > MaxPlain)
            return Secrets::State::Full;
        size += 3 + field.second.size();
    }
    size = (size / PadBytes + 1) * PadBytes; // at least one zero
    if (size > MaxPlain)
        return Secrets::State::Full;
    plain->reserve(size);
    for (const auto &field : fields) {
        *plain += static_cast<char>(field.first);
        *plain += static_cast<char>(field.second.size() & 0xFF);
        *plain += static_cast<char>(field.second.size() >> 8);
        *plain += field.second;
    }
    plain->resize(size, '\0');
    return Secrets::State::Ok;
}

bool unpack(const osc::Bytes &plain, Secrets::Fields *fields)
{
    const auto at = [&plain](std::size_t i) { return static_cast<std::uint8_t>(plain[i]); };
    // No reallocation: it would leave copies
    std::size_t from = 0, count = 0;
    for (; from + 2 < plain.size() && at(from) != 0; ++count)
        from += 3 + (at(from + 1) | at(from + 2) << 8);
    fields->reserve(count);
    from = 0;
    while (from < plain.size() && at(from) != 0) {
        if (plain.size() - from < 3)
            return false;
        const std::size_t size = at(from + 1) | at(from + 2) << 8;
        if (plain.size() - from - 3 < size)
            return false;
        fields->emplace_back(at(from), std::string());
        fields->back().second.assign(plain, from + 3, size);
        from += 3 + size;
    }
    return from < plain.size();
}

} // namespace

struct Secrets::Key
{
    Secret key;
    osc::Bytes id;
    bool rest = false; // empty file, left by a power cut
};

void wipe(Secrets::Fields *fields)
{
    for (auto &field : *fields)
        osc::wipe(&field.second);
    fields->clear();
}

bool formatCard(const Storage &card, Secret *held)
{
    constexpr int Tries = 3;
    if (card.state() == Storage::State::Ready) {
        Secret key;
        Storage::Read read = Storage::Read::Failed;
        for (int i = 0; i < Tries && read == Storage::Read::Failed; ++i)
            read = card.read(Secrets::KeyPath, &key.bytes);
        if (read == Storage::Read::Failed)
            return false;
        if (read == Storage::Read::Ok) // maybe a newer one
            held->bytes.swap(key.bytes);
    }
    if (!card.format())
        return false;
    for (int i = 0; i < Tries && !held->bytes.empty(); ++i) {
        if (card.write(Secrets::KeyPath, held->bytes, true) == Storage::Written::Ok)
            osc::wipe(&held->bytes);
    }
    return held->bytes.empty();
}

Secrets::Secrets(Storage card, Hooks hooks) : m_card(std::move(card)), m_hooks(std::move(hooks)) {}

osc::Bytes Secrets::idOf(const osc::Bytes &key) const
{
    return m_hooks.hmac(key, "omnispool-device-key/1").substr(0, IdBytes);
}

Secrets::State Secrets::loadKey(Key *key) const
{
    switch (m_card.state()) {
    case Storage::State::NoCard:
        return State::NoCard;
    case Storage::State::NoFileSystem:
        return State::NoFileSystem;
    case Storage::State::Ready:
        break;
    }
    Secret file;
    const Storage::Read read = m_card.read(KeyPath, &file.bytes);
    if (read == Storage::Read::Missing)
        return State::NoKey;
    if (read == Storage::Read::Failed) {
        // The card failed, or too large
        std::size_t size = 0;
        const auto count = [&size](const char *, std::size_t n) { return (size += n) <= MaxKeyFile; };
        return m_card.pieces(KeyPath, count) == Storage::Read::Ok && size > MaxKeyFile ? State::BadKey : State::KeyNotRead;
    }
    if (file.bytes.size() > MaxKeyFile)
        return State::BadKey;
    key->rest = file.bytes.empty();
    if (key->rest)
        return State::NoKey;

    int line = 0, keys = 0, ids = 0;
    bool good = true;
    std::size_t from = file.bytes.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    while (from < file.bytes.size()) {
        const std::size_t end = std::min(file.bytes.find('\n', from), file.bytes.size());
        std::size_t to = end;
        while (to > from && (file.bytes[to - 1] == '\r' || file.bytes[to - 1] == ' '))
            --to;
        const std::string_view text(file.bytes.data() + from, to - from);
        const auto starts = [text](const char *with) { return text.substr(0, std::strlen(with)) == with; };
        if (line++ == 0) {
            if (!starts(FirstLine))
                return State::BadKey;
            const std::string_view version = text.substr(std::strlen(FirstLine));
            if (version != "1") {
                const bool number = !version.empty() && version[0] != '0'
                    && version.find_first_not_of("0123456789") == std::string_view::npos;
                return number ? State::Newer : State::BadKey;
            }
        } else if (starts("key=")) {
            good = good && ++keys == 1 && osc::fromHex(text.substr(4), &key->key.bytes);
        } else if (starts("id=")) {
            good = good && ++ids == 1 && osc::fromHex(text.substr(3), &key->id);
        }
        from = end + 1;
    }
    good = good && key->key.bytes.size() == KeyBytes && key->id.size() == IdBytes && key->id == idOf(key->key.bytes);
    return good ? State::Ok : State::BadKey;
}

Secrets::State Secrets::makeKey(Key *key) const
{
    key->key.bytes = m_hooks.random(KeyBytes);
    if (key->key.bytes.size() != KeyBytes)
        return State::NoRandom;
    key->id = idOf(key->key.bytes);
    if (key->id.size() != IdBytes)
        return State::NotStored;
    const Secret hex(osc::toHex(key->key.bytes));
    Secret file;
    file.bytes.reserve(MaxKeyFile);
    file.bytes += FirstLine;
    file.bytes += "1\nSecret. With the device, this file opens its saved passwords. Keep a copy.\nkey=";
    file.bytes += hex.bytes;
    file.bytes += "\nid=" + osc::toHex(key->id) + '\n';
    // Never replaces a file with content
    return m_card.write(KeyPath, file.bytes, key->rest) == Storage::Written::Ok ? State::Ok : State::KeyNotSaved;
}

bool Secrets::has(const char *name) const
{
    osc::Bytes record;
    return m_hooks.load(name, &record) != Storage::Read::Missing;
}

bool Secrets::erase(const char *name) const
{
    return m_hooks.erase(name);
}

Secrets::State Secrets::key() const
{
    Key key;
    return loadKey(&key);
}

Secrets::State Secrets::read(const char *name, Fields *fields) const
{
    osc::Bytes record;
    if (m_hooks.load(name, &record) != Storage::Read::Ok)
        return State::NotReadable;
    if (record.empty())
        return State::Damaged;
    if (record[0] != Version)
        return static_cast<std::uint8_t>(record[0]) > Version ? State::Newer : State::Damaged;
    if (record.size() < HeadBytes + NonceBytes + TagBytes)
        return State::Damaged;
    Key key;
    const State state = loadKey(&key);
    return state == State::Ok ? open(name, record, key, fields) : state;
}

Secrets::State Secrets::open(const char *name, const osc::Bytes &record, const Key &key, Fields *fields) const
{
    const osc::Bytes head = record.substr(0, HeadBytes);
    if (head.substr(1) != key.id)
        return State::OtherKey;
    Secret plain;
    Fields found;
    if (!m_hooks.open(key.key.bytes, record.substr(HeadBytes, NonceBytes), adOf(name, head),
                      record.substr(HeadBytes + NonceBytes), &plain.bytes)
        || !unpack(plain.bytes, &found)) {
        wipe(&found);
        return State::Damaged;
    }
    *fields = std::move(found);
    return State::Ok;
}

Secrets::State Secrets::write(const char *name, const Fields &fields, bool createKey) const
{
    Key key;
    Secret plain;
    State state = pack(fields, &plain.bytes); // before a new key
    if (state == State::Ok)
        state = loadKey(&key);
    if (state == State::NoKey && createKey)
        state = makeKey(&key);
    if (state != State::Ok)
        return state;
    const osc::Bytes nonce = m_hooks.random(NonceBytes), head = Version + key.id;
    if (nonce.size() != NonceBytes)
        return State::NoRandom;
    const osc::Bytes sealed = m_hooks.seal(key.key.bytes, nonce, adOf(name, head), plain.bytes);
    const osc::Bytes record = head + nonce + sealed;
    if (sealed.size() != plain.bytes.size() + TagBytes || !m_hooks.store(name, record))
        return State::NotStored;
    // The card may be gone by now
    osc::Bytes stored;
    Fields back;
    const bool same = m_hooks.load(name, &stored) == Storage::Read::Ok && stored == record
        && open(name, stored, key, &back) == State::Ok && back == fields;
    wipe(&back);
    return same ? State::Ok : State::NotStored;
}

osc::Text Secrets::notSavedNewer()
{
    //: %1 = file name
    return OSC_TR("OsdWifi", "Not saved: the key file %1 is from a newer firmware.").arg(KeyPath);
}

osc::Text Secrets::text(State state)
{
    switch (state) {
    case State::Ok:
        break;
    case State::NoCard:
        return cardError(Storage::State::NoCard);
    case State::NoFileSystem:
        return cardError(Storage::State::NoFileSystem);
    case State::NoKey:
    case State::OtherKey:
        return OSC_TR("OsdSecrets", "This microSD card does not have the key of the saved password. Insert the right "
                                    "card or enter the password again.");
    case State::BadKey:
        return OSC_TR("OsdSecrets", "The key file %1 cannot be read. Restore it from your copy.").arg(KeyPath);
    case State::KeyNotRead:
        return OSC_TR("OsdSecrets", "The microSD card could not be read. Try again.");
    case State::Newer:
        return OSC_TR("OsdSecrets", "Saved by a newer firmware.");
    case State::Damaged:
        return OSC_TR("OsdSecrets", "The saved password is damaged. Enter it again.");
    case State::KeyNotSaved:
        return OSC_TR("OsdSecrets", "The key could not be saved on the microSD card.");
    case State::NoRandom:
        return OSC_TR("OsdSecrets", "No secure random numbers. Restart the device and try again.");
    case State::NotStored:
    case State::Full:
        return OSC_TR("OsdSecrets", "The password could not be saved in the device.");
    case State::NotReadable:
        return OSC_TR("OsdSecrets", "The memory of the device cannot be read. Restart the device.");
    }
    return {};
}

} // namespace osd
