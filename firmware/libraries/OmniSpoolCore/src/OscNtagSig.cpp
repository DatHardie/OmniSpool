#include "OscNtagSig.h"
#include "OscEcdsa.h"

namespace osc::ntagsig {
namespace {

Bytes publicKey(Key key)
{
    Bytes b;
    fromHex(key == Key::Icode
                // Proxmark3 originality.c, no NXP document
                ? "8878A2A2D3EEC336B4F261A082BD71F9BE11C4E2E896648B32EFA59CEA6E59F0"
                // AN11350
                : "494E1A386D3D3CFE3DC10E5DE68A499B1C202DB5B132393E89ED19FE5BE8BC61",
            &b);
    return b;
}

} // namespace

bool verify(const Bytes &uid, const Bytes &signature, Key key)
{
    // The UID is the message, not hashed
    return ecdsa::verify(ecdsa::Curve::Secp128r1, publicKey(key), uid.substr(0, 16), signature);
}

Origin origin(const Bytes &uid, const Bytes &signature, bool sigRead, Key key)
{
    if (!sigRead)
        return Origin::Unknown;
    return verify(uid, signature, key) ? Origin::Nxp : Origin::Other;
}

} // namespace osc::ntagsig
