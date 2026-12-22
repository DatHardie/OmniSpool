#include "exportcrypto.h"

#include "corebridge.h"

#include <QCoreApplication>

#ifdef OMNISPOOL_HAVE_SODIUM
#include <sodium.h>
#endif

using namespace Qt::StringLiterals;

namespace exportcrypto {

namespace {

#ifdef OMNISPOOL_HAVE_SODIUM
static_assert(osc::pwexport::KeyBytes == crypto_aead_xchacha20poly1305_ietf_KEYBYTES);
static_assert(osc::pwexport::SaltBytes == crypto_pwhash_SALTBYTES);
static_assert(osc::pwexport::NonceBytes == crypto_aead_xchacha20poly1305_ietf_NPUBBYTES);
static_assert(osc::pwexport::TagBytes == crypto_aead_xchacha20poly1305_ietf_ABYTES);

const osc::Bytes &associatedData()
{
    static const osc::Bytes ad = osc::pwexport::AssociatedData;
    return ad;
}

auto *bytes(osc::Bytes &a)
{
    return reinterpret_cast<unsigned char *>(a.data());
}

auto *bytes(const osc::Bytes &a)
{
    return reinterpret_cast<const unsigned char *>(a.data());
}

bool deriveKey(unsigned char *key, const QString &passphrase, const osc::pwexport::File &file)
{
    const QByteArray pass = passphrase.toUtf8();
    return crypto_pwhash(key, crypto_aead_xchacha20poly1305_ietf_KEYBYTES, pass.constData(),
                         quint64(pass.size()), bytes(file.salt), quint64(file.cost.passes),
                         file.cost.memory, crypto_pwhash_ALG_ARGON2ID13) == 0;
}
#endif

} // namespace

bool available()
{
#ifdef OMNISPOOL_HAVE_SODIUM
    return sodium_init() >= 0;
#else
    return false;
#endif
}

QString passphraseProblem(const QString &passphrase, bool forDevice)
{
    if (forDevice && !osc::pwexport::isDevicePassphrase(corebridge::toStd(passphrase)))
        return QCoreApplication::translate("exportcrypto", "For the display device, the export password needs %1 to %2 "
                                                           "characters: only a–z, A–Z, digits and ASCII symbols.")
            .arg(MinDevicePassphraseLength)
            .arg(MaxDevicePassphraseLength);
    if (passphrase.size() < MinPassphraseLength)
        return QCoreApplication::translate("exportcrypto", "The export password needs at least %1 characters.")
            .arg(MinPassphraseLength);
    return {};
}

QByteArray encrypt(const QByteArray &plain, const QString &passphrase, QString *error, bool forDevice)
{
#ifdef OMNISPOOL_HAVE_SODIUM
    if (!available()) {
        *error = QCoreApplication::translate("exportcrypto", "The encryption library could not be initialized.");
        return {};
    }
    *error = passphraseProblem(passphrase, forDevice);
    if (!error->isEmpty())
        return {};
    osc::pwexport::File file;
    file.cost = forDevice ? osc::pwexport::Device : osc::pwexport::Computer;
    file.salt.resize(osc::pwexport::SaltBytes);
    file.nonce.resize(osc::pwexport::NonceBytes);
    randombytes_buf(file.salt.data(), file.salt.size());
    randombytes_buf(file.nonce.data(), file.nonce.size());
    unsigned char key[osc::pwexport::KeyBytes];
    if (!deriveKey(key, passphrase, file)) {
        *error = QCoreApplication::translate("exportcrypto", "Not enough memory to derive the key.");
        return {};
    }
    file.cipher.resize(size_t(plain.size()) + osc::pwexport::TagBytes);
    unsigned long long size = 0;
    crypto_aead_xchacha20poly1305_ietf_encrypt(
        bytes(file.cipher), &size, reinterpret_cast<const unsigned char *>(plain.constData()), quint64(plain.size()),
        bytes(associatedData()), associatedData().size(), nullptr, bytes(file.nonce), key);
    sodium_memzero(key, sizeof(key));
    file.cipher.resize(size);
    return corebridge::toQByteArray(osc::pwexport::fileText(file));
#else
    Q_UNUSED(plain)
    Q_UNUSED(passphrase)
    Q_UNUSED(forDevice)
    *error = QCoreApplication::translate("exportcrypto", "This build has no encryption support (libsodium).");
    return {};
#endif
}

QByteArray decrypt(const QByteArray &content, const QString &passphrase, QString *error)
{
#ifdef OMNISPOOL_HAVE_SODIUM
    if (!available()) {
        *error = QCoreApplication::translate("exportcrypto", "The encryption library could not be initialized.");
        return {};
    }
    osc::JsonObject json;
    osc::pwexport::File file;
    switch (corebridge::parseJsonObject(corebridge::toBytes(content), &json)
                ? osc::pwexport::readFile(json, osc::pwexport::MaxMemory, &file)
                : osc::pwexport::State::Foreign) {
    case osc::pwexport::State::Ok:
        break;
    case osc::pwexport::State::Foreign:
        *error = QCoreApplication::translate("exportcrypto", "The file is not an OmniSpool password export.");
        return {};
    case osc::pwexport::State::Damaged:
    case osc::pwexport::State::TooMuchMemory:
        *error = QCoreApplication::translate("exportcrypto", "The password export is damaged.");
        return {};
    }
    unsigned char key[osc::pwexport::KeyBytes];
    if (!deriveKey(key, passphrase, file)) {
        *error = QCoreApplication::translate("exportcrypto", "Not enough memory to derive the key.");
        return {};
    }
    QByteArray plain(qsizetype(file.cipher.size()), '\0');
    unsigned long long size = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
        reinterpret_cast<unsigned char *>(plain.data()), &size, nullptr, bytes(file.cipher), file.cipher.size(),
        bytes(associatedData()), associatedData().size(), bytes(file.nonce), key);
    sodium_memzero(key, sizeof(key));
    if (rc != 0) {
        *error = QCoreApplication::translate("exportcrypto", "Wrong export password or damaged file.");
        return {};
    }
    plain.resize(qsizetype(size));
    return plain;
#else
    Q_UNUSED(content)
    Q_UNUSED(passphrase)
    *error = QCoreApplication::translate("exportcrypto", "This build has no encryption support (libsodium).");
    return {};
#endif
}

} // namespace exportcrypto
