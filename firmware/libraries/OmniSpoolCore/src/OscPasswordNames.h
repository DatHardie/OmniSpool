#ifndef OSC_PASSWORDNAMES_H
#define OSC_PASSWORDNAMES_H

#include <string>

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
    // Password of a possibly stopped write, likewise
    virtual std::string pendingForUid(const std::string &uid) const = 0;
    virtual void setPendingForUid(const std::string &uid, const std::string &name) = 0;
    // Forgets both
    virtual void clearUid(const std::string &uid) = 0;
};

} // namespace osc

#endif // OSC_PASSWORDNAMES_H
