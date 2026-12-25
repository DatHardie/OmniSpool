#ifndef OSD_OPENPASSWORDS_H
#define OSD_OPENPASSWORDS_H

#include "OsdMode.h"

#include <OscWriteCheck.h>

#include <string>
#include <utility>
#include <vector>

namespace osd {

// The saved passwords during one process
class OpenPasswords
{
public:
    explicit OpenPasswords(Passwords *saved) : m_saved(saved) {}
    ~OpenPasswords() { close(); }
    OpenPasswords(const OpenPasswords &) = delete;
    OpenPasswords &operator=(const OpenPasswords &) = delete;

    osc::PasswordNames *names() { return m_saved ? static_cast<osc::PasswordNames *>(m_saved) : &m_none; }
    Passwords *saved() const { return m_saved; }
    Passwords::State open()
    {
        if (m_saved && !m_saved->isOpen())
            m_state = m_saved->open();
        return m_state;
    }
    void close()
    {
        if (m_saved)
            m_saved->close();
    }
    // Also after a tag that asked for none
    void start() { m_uid.clear(); }
    // The chosen one, empty if not saved
    // error: why they do not open
    std::string start(const std::string &chosen, osc::Text *error)
    {
        start();
        if (chosen.empty())
            return {};
        *error = Passwords::text(open());
        // Only saved ones: the device shows no digits
        return error->isEmpty() && names()->contains(chosen) ? chosen : std::string();
    }
    std::vector<osc::Bytes> forTag(const std::string &uid, const std::string &chosen)
    {
        m_uid = uid;
        m_chosen = chosen;
        return m_saved && open() == Passwords::State::Ok ? m_saved->forTag(uid, chosen) : std::vector<osc::Bytes>();
    }
    // For tags on which the analysis tries none
    bool has(const std::string &uid, const std::string &chosen)
    {
        std::vector<osc::Bytes> found = forTag(uid, chosen);
        for (osc::Bytes &password : found)
            osc::wipe(&password);
        return !found.empty();
    }
    template <typename Flow>
    osc::FlowNext fetch(const std::string &name, Flow *flow)
    {
        const Passwords::Entry *entry = m_saved ? m_saved->entry(name) : nullptr;
        return entry ? flow->fetched(entry->password.pwd, entry->password.pack)
                     : flow->notFetched(OSC_TR("OsdMode", "This password is not saved in the device."));
    }
    osc::Text exportHint(const std::string &name) const
    {
        const Passwords::Entry *entry = m_saved ? m_saved->entry(name) : nullptr;
        if (!entry || entry->backedUp)
            return {};
        return OSC_TR("OsdMode", "Only this device has the password “%1”. Export it in the settings.").arg(name);
    }
    // Why none of the saved ones fits
    std::vector<osc::Text> explained(std::vector<osc::Text> reasons, const osc::taganalysis::Report &report,
                                     bool reset = false)
    {
        if (!m_saved || report.identity.uid != m_uid || !needsPassword(reasons, report, reset))
            return reasons;
        if (m_state != Passwords::State::Ok) {
            reasons.push_back(Passwords::text(m_state));
            return reasons;
        }
        if (!osc::writecheck::countsPasswords(report))
            return reasons;
        std::string next; // only one was tried
        const std::string name = m_saved->refusedFirst(m_uid, m_chosen, &next);
        if (name.empty())
            return reasons;
        osc::Text text = OSC_TR("OsdMode", "The tag refused the saved password “%1”. It counts wrong passwords and "
                                           "locks itself for good after too many of them.").arg(name);
        if (!next.empty())
            text = osc::Text("", "%1 %2").arg(text).arg(OSC_TR("OsdMode", "The next try uses “%1”.").arg(next));
        replaceUnknown(&reasons, text);
        return reasons;
    }

private:
    Passwords *m_saved;
    osc::NoPasswordNames m_none;
    std::string m_uid; // of the tag they were asked for
    std::string m_chosen;
    Passwords::State m_state = Passwords::State::Ok;
};

} // namespace osd

#endif // OSD_OPENPASSWORDS_H
