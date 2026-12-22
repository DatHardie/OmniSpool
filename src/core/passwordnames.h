#ifndef PASSWORDNAMES_H
#define PASSWORDNAMES_H

#include "corebridge.h"
#include "passwordstore.h"

#include <OscPasswordNames.h>

// Password names of the store, for OmniSpoolCore
class PasswordNames : public osc::PasswordNames
{
public:
    explicit PasswordNames(PasswordStore *store) : m_store(store) {}

    bool contains(const std::string &name) const override { return m_store->contains(corebridge::fromStd(name)); }
    std::string forUid(const std::string &uid) const override
    {
        return corebridge::toStd(m_store->passwordForUid(corebridge::fromStd(uid)));
    }
    void setForUid(const std::string &uid, const std::string &name) override
    {
        m_store->setPasswordForUid(corebridge::fromStd(uid), corebridge::fromStd(name));
    }
    std::string pendingForUid(const std::string &uid) const override
    {
        return corebridge::toStd(m_store->pendingPasswordForUid(corebridge::fromStd(uid)));
    }
    void setPendingForUid(const std::string &uid, const std::string &name) override
    {
        m_store->setPendingPasswordForUid(corebridge::fromStd(uid), corebridge::fromStd(name));
    }
    void clearUid(const std::string &uid) override { m_store->clearUid(corebridge::fromStd(uid)); }

private:
    PasswordStore *m_store;
};

#endif // PASSWORDNAMES_H
