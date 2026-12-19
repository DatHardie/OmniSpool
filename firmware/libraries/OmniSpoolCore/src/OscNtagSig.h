#ifndef OSC_NTAGSIG_H
#define OSC_NTAGSIG_H

#include "OscBytes.h"

// NXP originality signature: NTAG21x (AN11350), SLIX2 (SL2S2602)
namespace osc::ntagsig {

enum class Origin {
    Unknown, // no signature read
    Nxp,     // valid NXP signature
    Other,   // missing or invalid signature
};

// NXP public key
enum class Key { Ntag21x, Icode };

// ECDSA secp128r1 over the UID, NXP public key
bool verify(const Bytes &uid, const Bytes &signature, Key key = Key::Ntag21x);
// sigRead false: Unknown; empty sig: Other
Origin origin(const Bytes &uid, const Bytes &signature, bool sigRead, Key key = Key::Ntag21x);

} // namespace osc::ntagsig

#endif // OSC_NTAGSIG_H
