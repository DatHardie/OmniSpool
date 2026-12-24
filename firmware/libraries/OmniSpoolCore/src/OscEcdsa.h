#ifndef OSC_ECDSA_H
#define OSC_ECDSA_H

#include "OscBytes.h"

// Checks ECDSA signatures; no signing, no secrets
namespace osc::ecdsa {

enum class Curve { Secp128r1, P256 };

// key: x and y; hash at most one field element
// signature: r and s; all big-endian
bool verify(Curve curve, const Bytes &key, const Bytes &hash, const Bytes &signature);

} // namespace osc::ecdsa

#endif // OSC_ECDSA_H
