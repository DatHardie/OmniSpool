#ifndef EXPORTCRYPTO_H
#define EXPORTCRYPTO_H

#include <QByteArray>
#include <QString>

// Passwort-Export: Argon2id + XChaCha20-Poly1305 (libsodium)
namespace exportcrypto {

inline constexpr int MinPassphraseLength = 8;

bool available();
QByteArray encrypt(const QByteArray &plain, const QString &passphrase, QString *error);
QByteArray decrypt(const QByteArray &file, const QString &passphrase, QString *error);

} // namespace exportcrypto

#endif // EXPORTCRYPTO_H
