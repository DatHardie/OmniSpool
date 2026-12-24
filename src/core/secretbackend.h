#ifndef SECRETBACKEND_H
#define SECRETBACKEND_H

#include <QByteArray>
#include <QHash>
#include <QString>

#include <functional>
#include <memory>

// Keeps secrets: system password store or memory
class SecretBackend
{
public:
    using Done = std::function<void(bool ok, const QByteArray &data, const QString &error)>;

    virtual ~SecretBackend() = default;
    virtual bool isPersistent() const = 0;
    virtual void read(const QString &key, Done done) = 0;
    virtual void write(const QString &key, const QByteArray &data, Done done) = 0;
    virtual void remove(const QString &key, Done done) = 0;

    // Error text of read() for a missing entry
    static QString notFoundText();

    // QtKeychain if built in; OMNISPOOL_NO_KEYCHAIN=1 forces memory
    static std::unique_ptr<SecretBackend> createSystemBackend();
};

// This session only (tests, builds without QtKeychain)
class MemorySecretBackend : public SecretBackend
{
public:
    bool isPersistent() const override { return false; }
    void read(const QString &key, Done done) override;
    void write(const QString &key, const QByteArray &data, Done done) override;
    void remove(const QString &key, Done done) override;

private:
    QHash<QString, QByteArray> m_data;
};

#endif // SECRETBACKEND_H
