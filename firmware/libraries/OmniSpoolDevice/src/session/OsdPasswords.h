#ifndef OSD_PASSWORDS_H
#define OSD_PASSWORDS_H

#include "OsdSecrets.h"

#include <OmniSpoolCore.h>

#include <string>
#include <vector>

namespace osd {

// Tag passwords of the device, see Secrets
// In RAM only between open() and close();
// a process copies those of its tag
class Passwords : public osc::PasswordNames
{
public:
    using State = Secrets::State;
    struct Entry
    {
        osc::pwexport::Password password;
        bool backedUp = false; // in an export file or from one
        std::uint8_t slot = 0; // others refer to it
        std::uint8_t flags = 0; // of a newer firmware
    };
    struct Merged
    {
        int added = 0;
        int renamed = 0; // of them
    };

    // Hex, length of a known kind
    static bool isUid(const std::string &uid);

    explicit Passwords(Secrets secrets);
    State key() const { return m_secrets.key(); } // of the card
    ~Passwords() override { close(); }
    Passwords(const Passwords &) = delete;
    Passwords &operator=(const Passwords &) = delete;

    // Without the card
    bool stored() const { return m_secrets.has(Record); }
    bool eraseAll();
    // Nothing stored: Ok, also without the card
    State open();
    void close();
    bool isOpen() const { return m_open; }

    const std::vector<Entry> &entries() const { return m_data.entries; }
    const Entry *entry(const std::string &name) const { return find(m_data, name); }
    // PWD and PACK this tag may have; chosen: one more
    std::vector<osc::Bytes> forTag(const std::string &uid, const std::string &chosen = {}) const;
    // The tag refused the first of these: name of it
    // From now on it comes last; next: then first, if untried
    std::string refusedFirst(const std::string &uid, const std::string &chosen, std::string *next);
    // The name of one of these
    std::string nameFor(const std::string &uid, const osc::Bytes &password) const;
    // The same, open for this only; problem: why none
    std::vector<osc::Bytes> lookUp(const std::string &uid, osc::Text *problem);
    int tags(const std::string &name) const; // that may have it
    osc::pwexport::Content content() const;
    // These store at once; else all stays as it was
    // Random digits; the name must be free
    // NoKey: ask, then again with createKey
    State create(const std::string &name, bool createKey);
    State remove(const std::string &name);
    // As the import of the app; never replaces a password
    // NoKey: as above
    State merge(const osc::pwexport::Content &content, bool createKey, Merged *merged);
    State setBackedUp(); // all
    State last() const { return m_last; } // of the last change
    static osc::Text text(State state); // empty for Ok

    bool contains(const std::string &name) const override { return find(m_data, name) != nullptr; }
    std::string forUid(const std::string &uid) const override;
    void setForUid(const std::string &uid, const std::string &name) override;
    std::vector<std::string> pendingForUid(const std::string &uid) const override;
    bool addPendingForUid(const std::string &uid, const std::string &name) override;
    void clearUid(const std::string &uid) override;

private:
    static constexpr const char *Record = "tags";
    struct Data
    {
        std::vector<Entry> entries;
        osc::pwexport::Links linked, pending;
        Secrets::Fields others; // of a newer firmware
    };

    static const Entry *find(const Data &data, const std::string &name);
    static bool read(const Secrets::Fields &fields, Data *data);
    static Secrets::Fields fields(const Data &data);
    static void wipe(Data *data);
    bool isRefused(const std::string &uid, const std::string &name) const;
    // Linked, pending, chosen; refused ones last
    std::vector<const Entry *> candidates(const std::string &uid, const std::string &chosen) const;
    State change(Data next, bool createKey = false);

    Secrets m_secrets;
    Data m_data;
    osc::pwexport::Links m_refused; // until something changes
    bool m_open = false;
    State m_last = State::Ok;
};

} // namespace osd

#endif // OSD_PASSWORDS_H
