#ifndef NTAGSIGNATURE_H
#define NTAGSIGNATURE_H

#include <QByteArray>

// NTAG21x originality signature (NXP AN11350)
namespace ntagsig {

enum class Origin {
    Unknown, // no signature read
    Nxp,     // valid NXP signature
    Other,   // missing or invalid signature
};

// ECDSA secp128r1 over the UID, NXP public key
bool verify(const QByteArray &uid, const QByteArray &signature);
// sig empty: reader did not read it
Origin origin(const QByteArray &uid, const QByteArray &signature, bool sigRead);

} // namespace ntagsig

#endif // NTAGSIGNATURE_H
