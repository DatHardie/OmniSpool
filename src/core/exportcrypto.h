#ifndef EXPORTCRYPTO_H
#define EXPORTCRYPTO_H

#include <OscPasswordExport.h>

#include <QByteArray>
#include <QString>

// Password export: Argon2id + XChaCha20-Poly1305 (libsodium)
namespace exportcrypto {

inline constexpr int MinPassphraseLength = int(osc::pwexport::MinPassphrase);
inline constexpr int MinDevicePassphraseLength = int(osc::pwexport::MinDevicePassphrase);
inline constexpr int MaxDevicePassphraseLength = int(osc::pwexport::MaxDevicePassphrase);

bool available();
// Why not, for the user
QString unavailableText();
// Empty: the passphrase is good enough
QString passphraseProblem(const QString &passphrase, bool forDevice);
// forDevice: less memory, so the display opens it
QByteArray encrypt(const QByteArray &plain, const QString &passphrase, QString *error, bool forDevice = false);
QByteArray decrypt(const QByteArray &content, const QString &passphrase, QString *error);

} // namespace exportcrypto

#endif // EXPORTCRYPTO_H
