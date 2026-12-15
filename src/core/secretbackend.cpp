#include "secretbackend.h"

#include <QCoreApplication>

#ifdef OMNISPOOL_HAVE_KEYCHAIN
#include <qt6keychain/keychain.h>
#endif

using namespace Qt::StringLiterals;

QString SecretBackend::notFoundText()
{
    return QCoreApplication::translate("SecretBackend", "Entry not found.");
}

void MemorySecretBackend::read(const QString &key, Done done)
{
    const auto it = m_data.constFind(key);
    if (it == m_data.cend())
        done(false, {}, notFoundText());
    else
        done(true, *it, {});
}

void MemorySecretBackend::write(const QString &key, const QByteArray &data, Done done)
{
    m_data.insert(key, data);
    done(true, {}, {});
}

void MemorySecretBackend::remove(const QString &key, Done done)
{
    m_data.remove(key);
    done(true, {}, {});
}

#ifdef OMNISPOOL_HAVE_KEYCHAIN
namespace {

const auto Service = "OmniSpool"_L1;

// QtKeychain: Secret Service, Windows Credential Store, macOS Keychain
class KeychainSecretBackend : public SecretBackend
{
public:
    bool isPersistent() const override { return true; }

    void read(const QString &key, Done done) override
    {
        auto *job = new QKeychain::ReadPasswordJob(Service);
        job->setKey(key);
        QObject::connect(job, &QKeychain::Job::finished, job, [job, done] {
            done(job->error() == QKeychain::NoError, job->binaryData(),
                 job->error() == QKeychain::EntryNotFound ? notFoundText() : job->errorString());
        });
        job->start();
    }

    void write(const QString &key, const QByteArray &data, Done done) override
    {
        auto *job = new QKeychain::WritePasswordJob(Service);
        job->setKey(key);
        job->setBinaryData(data);
        QObject::connect(job, &QKeychain::Job::finished, job, [job, done] {
            done(job->error() == QKeychain::NoError, {}, job->errorString());
        });
        job->start();
    }

    void remove(const QString &key, Done done) override
    {
        auto *job = new QKeychain::DeletePasswordJob(Service);
        job->setKey(key);
        QObject::connect(job, &QKeychain::Job::finished, job, [job, done] {
            const bool ok = job->error() == QKeychain::NoError
                || job->error() == QKeychain::EntryNotFound;
            done(ok, {}, job->errorString());
        });
        job->start();
    }
};

} // namespace
#endif

std::unique_ptr<SecretBackend> SecretBackend::createSystemBackend()
{
#ifdef OMNISPOOL_HAVE_KEYCHAIN
    if (qEnvironmentVariableIntValue("OMNISPOOL_NO_KEYCHAIN") != 1)
        return std::make_unique<KeychainSecretBackend>();
#endif
    return std::make_unique<MemorySecretBackend>();
}
