#ifndef FAKEPASSWORDS_H
#define FAKEPASSWORDS_H

#include "fakewifi.h"

#include "core/corebridge.h"

#include <OscPasswordExportJson.h>
#include <OsdPasswordFiles.h>

#include <QJsonDocument>
#include <QJsonObject>

#include <string>

namespace fakepasswords {

// Key derivation; the test says when it ends
struct FakeKdf
{
    osd::Kdf hooks()
    {
        osd::Kdf kdf;
        kdf.start = [this](const osc::Bytes &passphrase, const osc::Bytes &salt, osc::pwexport::Cost cost) {
            if (busy)
                return false;
            busy = true;
            key = corebridge::hmacSha256(passphrase, salt + std::to_string(cost.passes) + ' '
                                                         + std::to_string(cost.memory));
#ifdef OMNISPOOL_HAVE_SODIUM
            if (real && crypto_pwhash(fakewifi::FakeVault::raw(key), key.size(), passphrase.data(), passphrase.size(),
                                      fakewifi::FakeVault::raw(salt), static_cast<unsigned long long>(cost.passes), cost.memory,
                                      crypto_pwhash_ALG_ARGON2ID13) != 0)
                key.clear();
#endif
            return true;
        };
        kdf.done = [this](osc::Bytes *out) {
            if (!busy || slow)
                return false;
            busy = false;
            *out = noMemory ? osc::Bytes() : key;
            return true;
        };
        return kdf;
    }
    osc::Bytes key;
    bool real = false, busy = false, slow = false, noMemory = false;
};

// As port/OsdJson.cpp
inline osc::pwexport::State readContent(const osc::Bytes &json, osc::pwexport::Content *content)
{
    return osc::pwexport::readContent(
        corebridge::Value(QJsonDocument::fromJson(corebridge::toQByteArray(json)).object()), content);
}

} // namespace fakepasswords

#endif // FAKEPASSWORDS_H
