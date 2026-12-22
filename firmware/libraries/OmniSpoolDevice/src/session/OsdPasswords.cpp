#include "OsdPasswords.h"

#include <algorithm>
#include <utility>

namespace osd {

namespace {

// Every field starts with the slot of its password
enum Field : std::uint8_t {
    PasswordField = 1, // flags, PWD, PACK, name
    LinkedField = 2,   // UID
    PendingField = 3,  // UID
};
constexpr std::uint8_t BackedUp = 1;
constexpr std::size_t MaxEntries = 256;

std::vector<std::string> namesOf(const std::vector<Passwords::Entry> &entries)
{
    std::vector<std::string> names;
    for (const Passwords::Entry &entry : entries)
        names.push_back(entry.password.name);
    return names;
}

// Fewer than MaxEntries are taken
std::uint8_t freeSlot(const std::vector<Passwords::Entry> &entries)
{
    std::uint8_t slot = 0;
    while (std::any_of(entries.begin(), entries.end(),
                       [slot](const Passwords::Entry &entry) { return entry.slot == slot; }))
        ++slot;
    return slot;
}

// "name (2)", cut to the space of the device
std::string freeName(const std::string &name, const std::vector<std::string> &taken)
{
    std::string candidate = name;
    for (int i = 2; std::find(taken.begin(), taken.end(), candidate) != taken.end(); ++i) {
        const std::string number = " (" + std::to_string(i) + ")";
        candidate = name;
        while (candidate.size() + number.size() > osc::pwexport::MaxDeviceName
               || !osc::pwexport::isDeviceName(candidate))
            candidate.pop_back();
        candidate += number;
    }
    return candidate;
}

template <typename Drop>
void eraseLinks(osc::pwexport::Links *links, Drop drop)
{
    links->erase(std::remove_if(links->begin(), links->end(), drop), links->end());
}

} // namespace

Passwords::Passwords(Secrets secrets) : m_secrets(std::move(secrets)) {}

bool Passwords::eraseAll()
{
    close();
    return m_secrets.erase(Record);
}

bool Passwords::isUid(const std::string &uid)
{
    osc::Bytes bytes;
    const std::size_t digits = uid.size();
    return (digits == 8 || digits == 14 || digits == 16 || digits == 20) && osc::fromHex(uid, &bytes);
}

Passwords::State Passwords::open()
{
    close();
    if (stored()) {
        Secrets::Fields stored;
        State state = m_secrets.read(Record, &stored);
        if (state == State::Ok && !read(stored, &m_data)) {
            wipe(&m_data);
            state = State::Damaged;
        }
        osd::wipe(&stored);
        if (state != State::Ok)
            return state;
    }
    m_open = true;
    return State::Ok;
}

void Passwords::close()
{
    wipe(&m_data);
    m_open = false;
}

void Passwords::wipe(Data *data)
{
    for (Entry &entry : data->entries) {
        osc::wipe(&entry.password.pwd);
        osc::wipe(&entry.password.pack);
    }
    osd::wipe(&data->others);
    *data = {};
}

bool Passwords::read(const Secrets::Fields &fields, Data *data)
{
    data->entries.reserve(fields.size()); // no copies while it grows
    for (const auto &[id, value] : fields) {
        if (value.empty())
            return false;
        const auto slot = static_cast<std::uint8_t>(value[0]);
        if (id != PasswordField) {
            const auto owner = std::find_if(data->entries.begin(), data->entries.end(),
                                            [slot](const Entry &entry) { return entry.slot == slot; });
            if (owner == data->entries.end())
                return false;
            const std::string uid = osc::toHex(value.substr(1));
            if (id == LinkedField || id == PendingField) {
                if (!isUid(uid))
                    return false;
                (id == LinkedField ? data->linked : data->pending).emplace_back(uid, owner->password.name);
            } else {
                data->others.emplace_back(id, value);
            }
            continue;
        }
        if (value.size() < 9)
            return false;
        Entry entry;
        entry.slot = slot;
        entry.flags = static_cast<std::uint8_t>(value[1]);
        entry.backedUp = entry.flags & BackedUp;
        entry.password = {value.substr(8), value.substr(2, 4), value.substr(6, 2)};
        if (!osc::pwexport::isDeviceName(entry.password.name) || find(*data, entry.password.name)
            || std::any_of(data->entries.begin(), data->entries.end(),
                           [slot](const Entry &other) { return other.slot == slot; }))
            return false;
        data->entries.push_back(std::move(entry));
    }
    return true;
}

Secrets::Fields Passwords::fields(const Data &data)
{
    Secrets::Fields out;
    out.reserve(data.entries.size() + data.linked.size() + data.pending.size() + data.others.size());
    for (const Entry &entry : data.entries) {
        out.emplace_back(PasswordField, std::string());
        std::string &value = out.back().second; // built in place
        value.reserve(8 + entry.password.name.size());
        value += static_cast<char>(entry.slot);
        value += static_cast<char>((entry.flags & ~BackedUp) | (entry.backedUp ? BackedUp : 0));
        value += entry.password.pwd;
        value += entry.password.pack;
        value += entry.password.name;
    }
    const auto links = [&](Field id, const osc::pwexport::Links &all) {
        for (const auto &[uid, name] : all) {
            osc::Bytes bytes;
            osc::fromHex(uid, &bytes);
            out.emplace_back(id, static_cast<char>(find(data, name)->slot) + bytes);
        }
    };
    links(LinkedField, data.linked);
    links(PendingField, data.pending);
    out.insert(out.end(), data.others.begin(), data.others.end());
    return out;
}

const Passwords::Entry *Passwords::find(const Data &data, const std::string &name)
{
    const auto it = std::find_if(data.entries.begin(), data.entries.end(),
                                 [&name](const Entry &entry) { return entry.password.name == name; });
    return it == data.entries.end() ? nullptr : &*it;
}

Passwords::State Passwords::change(Data next, bool createKey)
{
    if (!m_open)
        return m_last = State::NotStored;
    Secrets::Fields before = fields(m_data), after = fields(next);
    State state = State::Ok;
    if (before != after) {
        // A card with another key must not replace it
        if (stored()) {
            Secrets::Fields old;
            state = m_secrets.read(Record, &old);
            osd::wipe(&old);
            createKey = false;
        }
        if (state == State::Ok && !after.empty())
            state = m_secrets.write(Record, after, createKey);
        else if (state == State::Ok && !m_secrets.erase(Record))
            state = State::NotStored;
        if (state == State::Ok) {
            std::swap(m_data, next);
            m_refused.clear();
        }
    }
    osd::wipe(&before);
    osd::wipe(&after);
    wipe(&next);
    return m_last = state;
}

int Passwords::tags(const std::string &name) const
{
    std::vector<std::string> uids;
    for (const osc::pwexport::Links *links : {&m_data.linked, &m_data.pending}) {
        for (const auto &link : *links) {
            if (link.second == name && std::find(uids.begin(), uids.end(), link.first) == uids.end())
                uids.push_back(link.first);
        }
    }
    return static_cast<int>(uids.size());
}

osc::pwexport::Content Passwords::content() const
{
    osc::pwexport::Content content;
    content.passwords.reserve(m_data.entries.size());
    for (const Entry &entry : m_data.entries)
        content.passwords.push_back(entry.password);
    content.linked = m_data.linked;
    content.pending = m_data.pending;
    return content;
}

std::vector<const Passwords::Entry *> Passwords::candidates(const std::string &uid, const std::string &chosen) const
{
    std::vector<std::string> names = pendingForUid(uid);
    names.insert(names.begin(), forUid(uid));
    names.push_back(chosen);
    std::vector<const Entry *> found;
    for (const std::string &name : names) {
        const Entry *entry = find(m_data, name);
        if (entry && std::find(found.begin(), found.end(), entry) == found.end())
            found.push_back(entry);
    }
    std::stable_partition(found.begin(), found.end(), [&](const Entry *entry) {
        return !isRefused(uid, entry->password.name);
    });
    return found;
}

bool Passwords::isRefused(const std::string &uid, const std::string &name) const
{
    return std::find(m_refused.begin(), m_refused.end(), std::make_pair(uid, name)) != m_refused.end();
}

std::string Passwords::refusedFirst(const std::string &uid, const std::string &chosen, std::string *next)
{
    next->clear();
    std::vector<const Entry *> known = candidates(uid, chosen);
    if (known.empty())
        return {};
    const std::string name = known.front()->password.name;
    if (!isRefused(uid, name))
        m_refused.emplace_back(uid, name);
    known = candidates(uid, chosen);
    if (!isRefused(uid, known.front()->password.name)) {
        *next = known.front()->password.name;
        return name;
    }
    // All were: from the start again
    m_refused.erase(std::remove_if(m_refused.begin(), m_refused.end(),
                                   [&uid](const auto &refused) { return refused.first == uid; }),
                    m_refused.end());
    return name;
}

std::vector<osc::Bytes> Passwords::forTag(const std::string &uid, const std::string &chosen) const
{
    std::vector<osc::Bytes> found;
    for (const Entry *entry : candidates(uid, chosen))
        found.push_back(entry->password.pwd + entry->password.pack);
    return found;
}

std::string Passwords::nameFor(const std::string &uid, const osc::Bytes &password) const
{
    for (const Entry *entry : candidates(uid, {})) {
        if (entry->password.pwd + entry->password.pack == password)
            return entry->password.name;
    }
    return {};
}

std::vector<osc::Bytes> Passwords::lookUp(const std::string &uid, osc::Text *problem)
{
    *problem = {};
    if (m_open)
        return forTag(uid);
    if (!stored())
        return {};
    *problem = text(open());
    const std::vector<osc::Bytes> found = forTag(uid);
    close();
    return found;
}

Passwords::State Passwords::create(const std::string &name, bool createKey)
{
    if (!m_open || !osc::pwexport::isDeviceName(name) || contains(name))
        return m_last = State::NotStored;
    if (m_data.entries.size() == MaxEntries)
        return m_last = State::Full;
    Secret drawn(m_secrets.random(6));
    // As delivered: no protection
    while (drawn.bytes.compare(0, 4, osc::tagkeys::factoryPassword(), 0, 4) == 0)
        drawn.bytes = m_secrets.random(6);
    if (drawn.bytes.size() != 6)
        return m_last = State::NoRandom;
    Data next;
    next.entries.reserve(m_data.entries.size() + 1); // no copies while it grows
    next = m_data;
    Entry entry;
    entry.slot = freeSlot(next.entries);
    entry.password = {name, drawn.bytes.substr(0, 4), drawn.bytes.substr(4)};
    next.entries.push_back(std::move(entry));
    return change(std::move(next), createKey);
}

Passwords::State Passwords::remove(const std::string &name)
{
    const Entry *gone = find(m_data, name);
    if (!gone)
        return m_last = State::Ok;
    const auto slot = static_cast<char>(gone->slot);
    // Built anew: erasing would leave a copy
    Data next;
    next.entries.reserve(m_data.entries.size());
    for (const Entry &entry : m_data.entries) {
        if (&entry != gone)
            next.entries.push_back(entry);
    }
    next.linked = m_data.linked;
    next.pending = m_data.pending;
    next.others = m_data.others;
    const auto isName = [&name](const auto &link) { return link.second == name; };
    eraseLinks(&next.linked, isName);
    eraseLinks(&next.pending, isName);
    next.others.erase(std::remove_if(next.others.begin(), next.others.end(),
                                     [slot](const auto &field) { return field.second[0] == slot; }),
                      next.others.end());
    return change(std::move(next));
}

Passwords::State Passwords::merge(const osc::pwexport::Content &content, bool createKey, Merged *merged)
{
    Data next;
    next.entries.reserve(m_data.entries.size() + content.passwords.size()); // no copies while it grows
    next = m_data;
    Merged count;
    std::vector<std::pair<std::string, std::string>> names; // in the file, here
    for (const osc::pwexport::Password &password : content.passwords) {
        Entry entry;
        entry.password = password;
        entry.backedUp = true;
        std::string &name = entry.password.name;
        const bool good = osc::pwexport::isDeviceName(name); // always, from the app
        const auto isSame = [&password](const Entry &e) {
            return e.password.pwd == password.pwd && e.password.pack == password.pack;
        };
        const Entry *taken = find(next, name);
        auto same = next.entries.end();
        if (taken && isSame(*taken))
            same = next.entries.begin() + (taken - next.entries.data());
        else if (taken || !good) // renamed by an earlier import?
            same = std::find_if(next.entries.begin(), next.entries.end(), isSame);
        if (same != next.entries.end()) {
            same->backedUp = true;
            names.emplace_back(password.name, same->password.name);
            continue;
        }
        if (next.entries.size() == MaxEntries) {
            wipe(&next);
            return m_last = State::Full;
        }
        if (taken || !good)
            name = freeName(good ? name : "?", namesOf(next.entries));
        entry.slot = freeSlot(next.entries);
        ++count.added;
        count.renamed += name != password.name;
        names.emplace_back(password.name, name);
        next.entries.push_back(std::move(entry));
    }
    const auto nameOf = [&](const std::string &name) {
        const auto it = std::find_if(names.rbegin(), names.rend(), [&name](const auto &n) { return n.first == name; });
        return it == names.rend() ? std::string() : it->second;
    };
    const auto has = [](const osc::pwexport::Links &links, const std::string &uid) {
        return std::any_of(links.begin(), links.end(), [&uid](const auto &link) { return link.first == uid; });
    };
    const auto addPending = [&](const std::string &uid, const std::string &name) {
        const std::pair<std::string, std::string> link{uid, name};
        if (std::find(next.linked.begin(), next.linked.end(), link) == next.linked.end()
            && std::find(next.pending.begin(), next.pending.end(), link) == next.pending.end())
            next.pending.push_back(link);
    };
    for (const auto &[id, original] : content.linked) {
        const std::string uid = osc::upperAscii(id), name = nameOf(original);
        if (!isUid(uid) || name.empty())
            continue;
        // Which one is right shows the tag
        if (has(next.linked, uid) || has(next.pending, uid))
            addPending(uid, name);
        else
            next.linked.emplace_back(uid, name);
    }
    for (const auto &[id, original] : content.pending) {
        const std::string uid = osc::upperAscii(id), name = nameOf(original);
        if (isUid(uid) && !name.empty())
            addPending(uid, name);
    }
    const State state = change(std::move(next), createKey);
    if (state == State::Ok)
        *merged = count;
    return state;
}

Passwords::State Passwords::setBackedUp()
{
    Data next = m_data;
    for (Entry &entry : next.entries)
        entry.backedUp = true;
    return change(std::move(next));
}

std::string Passwords::forUid(const std::string &uid) const
{
    const std::string wanted = osc::upperAscii(uid);
    const auto it = std::find_if(m_data.linked.begin(), m_data.linked.end(),
                                 [&wanted](const auto &link) { return link.first == wanted; });
    return it == m_data.linked.end() ? std::string() : it->second;
}

void Passwords::setForUid(const std::string &uid, const std::string &name)
{
    const std::string wanted = osc::upperAscii(uid);
    if (!isUid(wanted) || !contains(name))
        return;
    Data next = m_data;
    const auto isTag = [&wanted](const auto &link) { return link.first == wanted; };
    eraseLinks(&next.linked, isTag);
    eraseLinks(&next.pending, isTag);
    next.linked.emplace_back(wanted, name);
    change(std::move(next));
}

std::vector<std::string> Passwords::pendingForUid(const std::string &uid) const
{
    const std::string wanted = osc::upperAscii(uid);
    std::vector<std::string> names;
    for (const auto &link : m_data.pending) {
        if (link.first == wanted)
            names.push_back(link.second);
    }
    return names;
}

bool Passwords::addPendingForUid(const std::string &uid, const std::string &name)
{
    const std::pair<std::string, std::string> link{osc::upperAscii(uid), name};
    if (!isUid(link.first) || !contains(name))
        return false;
    Data next = m_data;
    if (std::find(next.pending.begin(), next.pending.end(), link) == next.pending.end())
        next.pending.push_back(link);
    return change(std::move(next)) == State::Ok;
}

void Passwords::clearUid(const std::string &uid)
{
    const std::string wanted = osc::upperAscii(uid);
    Data next = m_data;
    const auto isTag = [&wanted](const auto &link) { return link.first == wanted; };
    eraseLinks(&next.linked, isTag);
    eraseLinks(&next.pending, isTag);
    change(std::move(next));
}

osc::Text Passwords::text(State state)
{
    switch (state) {
    case State::OtherKey: // never copy a key over it
        return OSC_TR("OsdPasswords", "This microSD card has another key than the saved tag passwords. Insert the "
                                      "right card.");
    case State::NoKey:
        return OSC_TR("OsdPasswords", "This microSD card does not have the key of the saved tag passwords. Insert the "
                                      "right card, or copy your key file to %1.").arg(Secrets::KeyPath);
    case State::Damaged:
        return OSC_TR("OsdPasswords", "The saved tag passwords are damaged.");
    case State::NotStored:
        return OSC_TR("OsdPasswords", "The tag passwords could not be saved in the device.");
    case State::Full:
        return OSC_TR("OsdPasswords", "The device has no more room for tag passwords. Delete some you do not need.");
    default:
        return Secrets::text(state);
    }
}

} // namespace osd
