#ifndef PASSWORDSTORE_H
#define PASSWORDSTORE_H

#include "secretbackend.h"

#include <QObject>
#include <QStringList>

#include <functional>
#include <memory>

// NTAG-Passwort: PWD (4 Byte) und PACK (2 Byte)
struct NtagPassword
{
    QString name;
    QByteArray pwd;
    QByteArray pack;

    bool isValid() const { return !name.trimmed().isEmpty() && pwd.size() == 4 && pack.size() == 2; }
    static NtagPassword generate(const QString &name);
    // 12 hex digits, or 8 with PACK 0000
    static NtagPassword fromHex(const QString &name, const QString &digits);
    QString digits() const; // PWD and PACK, 12 digits
};

/*
 * Benannte NTAG-Passwoerter: Geheimnisse im Backend (System-Passwortspeicher),
 * Namen und Zuordnung UID -> Name in QSettings. Export nur verschluesselt.
 */
class PasswordStore : public QObject
{
    Q_OBJECT

public:
    using Done = std::function<void(bool ok, const QString &error)>;
    using Fetched = std::function<void(bool ok, const NtagPassword &password, const QString &error)>;
    using Imported = std::function<void(bool ok, int added, int renamed, const QString &error)>;

    explicit PasswordStore(std::unique_ptr<SecretBackend> backend, QObject *parent = nullptr);
    ~PasswordStore() override;

    bool isPersistent() const;
    QStringList names() const;
    bool contains(const QString &name) const;

    void add(const NtagPassword &password, Done done);
    void fetch(const QString &name, Fetched done);
    void remove(const QString &name, Done done);

    QString passwordForUid(const QString &uid) const;
    void setPasswordForUid(const QString &uid, const QString &name);
    void clearUid(const QString &uid);
    // Passwords of possibly stopped writes
    QStringList pendingPasswordsForUid(const QString &uid) const;
    // false: the settings could not be saved
    bool addPendingPasswordForUid(const QString &uid, const QString &name);

    // forDevice: a file the display device can open
    void exportTo(const QString &path, const QString &passphrase, Done done, bool forDevice = false);
    void importFrom(const QString &path, const QString &passphrase, Imported done);

    static QString uniqueName(const QString &name, const QStringList &taken);

signals:
    void changed();

private:
    struct ExportState;
    struct ImportState;

    void setNames(const QStringList &names);
    void write(const NtagPassword &password, Done done);
    void exportNext(std::shared_ptr<ExportState> state);
    void importNext(std::shared_ptr<ImportState> state);
    void finishImport(const std::shared_ptr<ImportState> &state);

    std::unique_ptr<SecretBackend> m_backend;
    QStringList m_sessionNames; // ohne Systemspeicher
};

#endif // PASSWORDSTORE_H
