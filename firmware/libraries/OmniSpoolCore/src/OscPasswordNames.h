#ifndef OSC_PASSWORDNAMES_H
#define OSC_PASSWORDNAMES_H

#include <algorithm>
#include <string>
#include <vector>

namespace osc {

// Names of saved tag passwords, without secrets
class PasswordNames
{
public:
    virtual ~PasswordNames() = default;
    virtual bool contains(const std::string &name) const = 0;
    // Only names contains() knows, else empty
    virtual std::string forUid(const std::string &uid) const = 0;
    virtual void setForUid(const std::string &uid, const std::string &name) = 0;
    // Passwords of possibly stopped writes, likewise
    virtual std::vector<std::string> pendingForUid(const std::string &uid) const = 0;
    // One more, until setForUid() or clearUid(); false: not stored
    virtual bool addPendingForUid(const std::string &uid, const std::string &name) = 0;
    // Forgets all
    virtual void clearUid(const std::string &uid) = 0;

    // Linked, pending, chosen; each once
    std::vector<std::string> namesForTag(const std::string &uid, const std::string &chosen = {}) const
    {
        std::vector<std::string> all = pendingForUid(uid), names;
        all.insert(all.begin(), forUid(uid));
        all.push_back(chosen);
        for (const std::string &name : all) {
            if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end())
                names.push_back(name);
        }
        return names;
    }
};

// Without saved passwords
class NoPasswordNames : public PasswordNames
{
public:
    bool contains(const std::string &) const override { return false; }
    std::string forUid(const std::string &) const override { return {}; }
    void setForUid(const std::string &, const std::string &) override {}
    std::vector<std::string> pendingForUid(const std::string &) const override { return {}; }
    bool addPendingForUid(const std::string &, const std::string &) override { return true; }
    void clearUid(const std::string &) override {}
};

} // namespace osc

#endif // OSC_PASSWORDNAMES_H
