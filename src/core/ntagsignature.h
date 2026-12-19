#ifndef NTAGSIGNATURE_H
#define NTAGSIGNATURE_H

#include <OscNtagSig.h>

#include <QByteArray>

// NXP originality signature: NTAG21x (AN11350), SLIX2 (SL2S2602)
namespace ntagsig {

using Origin = osc::ntagsig::Origin;
using Key = osc::ntagsig::Key;

// ECDSA secp128r1 over the UID, NXP public key
bool verify(const QByteArray &uid, const QByteArray &signature, Key key = Key::Ntag21x);
// sigRead false: Unknown; empty sig: Other
Origin origin(const QByteArray &uid, const QByteArray &signature, bool sigRead, Key key = Key::Ntag21x);

} // namespace ntagsig

#endif // NTAGSIGNATURE_H
