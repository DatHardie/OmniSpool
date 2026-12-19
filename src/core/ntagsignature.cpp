#include "ntagsignature.h"

#include "corebridge.h"

// Qt types around osc::ntagsig
namespace ntagsig {

bool verify(const QByteArray &uid, const QByteArray &signature, Key key)
{
    return osc::ntagsig::verify(corebridge::toBytes(uid), corebridge::toBytes(signature), key);
}

Origin origin(const QByteArray &uid, const QByteArray &signature, bool sigRead, Key key)
{
    return osc::ntagsig::origin(corebridge::toBytes(uid), corebridge::toBytes(signature), sigRead, key);
}

} // namespace ntagsig
