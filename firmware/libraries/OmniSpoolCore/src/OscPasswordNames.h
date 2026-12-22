#ifndef OSC_PASSWORDNAMES_H
#define OSC_PASSWORDNAMES_H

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
};

} // namespace osc

#endif // OSC_PASSWORDNAMES_H
