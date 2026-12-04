#include "exportcrypto.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>

#ifdef OMNISPOOL_HAVE_SODIUM
#include <sodium.h>
#endif

using namespace Qt::StringLiterals;

namespace exportcrypto {

namespace {

const auto Format = "omnispool-ntag-passwords-encrypted"_L1;
const auto Kdf = "argon2id13"_L1;
constexpr int Version = 1;

#ifdef OMNISPOOL_HAVE_SODIUM
const QByteArray &associatedData()
{
    static const QByteArray ad = "omnispool-ntag-passwords-encrypted/1"_ba;
    return ad;
}

auto *bytes(QByteArray &a)
{
    return reinterpret_cast<unsigned char *>(a.data());
}

auto *bytes(const QByteArray &a)
{
    return reinterpret_cast<const unsigned char *>(a.constData());
}

bool deriveKey(unsigned char *key, const QString &passphrase, const QByteArray &salt,
               unsigned long long ops, size_t mem)
{
    const QByteArray pass = passphrase.toUtf8();
    return crypto_pwhash(key, crypto_aead_xchacha20poly1305_ietf_KEYBYTES, pass.constData(),
                         quint64(pass.size()), bytes(salt), ops, mem,
                         crypto_pwhash_ALG_ARGON2ID13) == 0;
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

QByteArray encrypt(const QByteArray &plain, const QString &passphrase, QString *error)
{
#ifdef OMNISPOOL_HAVE_SODIUM
    if (!available()) {
        *error = QCoreApplication::translate("exportcrypto", "The encryption library could not be initialized.");
        return {};
    }
    if (passphrase.size() < MinPassphraseLength) {
        *error = QCoreApplication::translate("exportcrypto", "The export password needs at least %1 characters.").arg(MinPassphraseLength);
        return {};
    }
    QByteArray salt(crypto_pwhash_SALTBYTES, '\0');
    QByteArray nonce(crypto_aead_xchacha20poly1305_ietf_NPUBBYTES, '\0');
    randombytes_buf(salt.data(), size_t(salt.size()));
    randombytes_buf(nonce.data(), size_t(nonce.size()));
    const unsigned long long ops = crypto_pwhash_OPSLIMIT_MODERATE;
    const size_t mem = crypto_pwhash_MEMLIMIT_MODERATE;
    unsigned char key[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
    if (!deriveKey(key, passphrase, salt, ops, mem)) {
        *error = QCoreApplication::translate("exportcrypto", "Not enough memory to derive the key.");
        return {};
    }
    QByteArray cipher(plain.size() + crypto_aead_xchacha20poly1305_ietf_ABYTES, '\0');
    unsigned long long cipherLen = 0;
    crypto_aead_xchacha20poly1305_ietf_encrypt(bytes(cipher), &cipherLen, bytes(plain),
                                               quint64(plain.size()), bytes(associatedData()),
                                               quint64(associatedData().size()), nullptr,
                                               bytes(nonce), key);
    sodium_memzero(key, sizeof(key));
    cipher.resize(qsizetype(cipherLen));
    const QJsonObject file{{u"format"_s, Format},
                           {u"version"_s, Version},
                           {u"kdf"_s, Kdf},
                           {u"opslimit"_s, double(ops)},
                           {u"memlimit"_s, double(mem)},
                           {u"salt"_s, QString::fromLatin1(salt.toBase64())},
                           {u"nonce"_s, QString::fromLatin1(nonce.toBase64())},
                           {u"ciphertext"_s, QString::fromLatin1(cipher.toBase64())}};
    return QJsonDocument(file).toJson(QJsonDocument::Indented);
#else
    Q_UNUSED(plain)
    Q_UNUSED(passphrase)
    *error = QCoreApplication::translate("exportcrypto", "This build has no encryption support (libsodium).");
    return {};
#endif
}

QByteArray decrypt(const QByteArray &file, const QString &passphrase, QString *error)
{
#ifdef OMNISPOOL_HAVE_SODIUM
    if (!available()) {
        *error = QCoreApplication::translate("exportcrypto", "The encryption library could not be initialized.");
        return {};
    }
    const QJsonObject o = QJsonDocument::fromJson(file).object();
    if (o.value(u"format").toString() != Format || o.value(u"version").toInt() != Version
        || o.value(u"kdf").toString() != Kdf) {
        *error = QCoreApplication::translate("exportcrypto", "The file is not an OmniSpool password export.");
        return {};
    }
    const double ops = o.value(u"opslimit").toDouble();
    const double mem = o.value(u"memlimit").toDouble();
    const QByteArray salt = QByteArray::fromBase64(o.value(u"salt").toString().toLatin1());
    const QByteArray nonce = QByteArray::fromBase64(o.value(u"nonce").toString().toLatin1());
    const QByteArray cipher = QByteArray::fromBase64(o.value(u"ciphertext").toString().toLatin1());
    // Grenzen schuetzen vor Speicher-Angriffen per Datei
    if (ops < crypto_pwhash_OPSLIMIT_MIN || ops > crypto_pwhash_OPSLIMIT_SENSITIVE
        || mem < crypto_pwhash_MEMLIMIT_MIN || mem > crypto_pwhash_MEMLIMIT_SENSITIVE
        || salt.size() != crypto_pwhash_SALTBYTES
        || nonce.size() != crypto_aead_xchacha20poly1305_ietf_NPUBBYTES
        || cipher.size() < qsizetype(crypto_aead_xchacha20poly1305_ietf_ABYTES)) {
        *error = QCoreApplication::translate("exportcrypto", "The password export is damaged.");
        return {};
    }
    unsigned char key[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
    if (!deriveKey(key, passphrase, salt, (unsigned long long)ops, size_t(mem))) {
        *error = QCoreApplication::translate("exportcrypto", "Not enough memory to derive the key.");
        return {};
    }
    QByteArray plain(cipher.size(), '\0');
    unsigned long long plainLen = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
        bytes(plain), &plainLen, nullptr, bytes(cipher), quint64(cipher.size()),
        bytes(associatedData()), quint64(associatedData().size()), bytes(nonce), key);
    sodium_memzero(key, sizeof(key));
    if (rc != 0) {
        *error = QCoreApplication::translate("exportcrypto", "Wrong export password or damaged file.");
        return {};
    }
    plain.resize(qsizetype(plainLen));
    return plain;
#else
    Q_UNUSED(file)
    Q_UNUSED(passphrase)
    *error = QCoreApplication::translate("exportcrypto", "This build has no encryption support (libsodium).");
    return {};
#endif
}

} // namespace exportcrypto
