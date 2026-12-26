#ifndef PASSWORDSTORE_H
#define PASSWORDSTORE_H

#include "frontend.h"
#include "secretbackend.h"

#include <OscPasswordExport.h>

#include <QMap>
#include <QObject>
#include <QStringList>

#include <functional>
#include <memory>

// NTAG password: PWD (4 bytes), PACK (2 bytes)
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

// Named tag passwords: secrets in the system keychain
// Names and UID links in QSettings; exports encrypted
class PasswordStore : public QObject
{
    Q_OBJECT

public:
    using Done = std::function<void(bool ok, const QString &error)>;
    // What export and import report
    static QString nothingToExportText();
    static QString exportedText(const QString &path);
    static QString importedText(int added, int renamed);
    // A new password typed twice, not the same
    static QString noMatchText();
    using Fetched = std::function<void(bool ok, const NtagPassword &password, const QString &error)>;
    // Password by name, also one of this session
    using Fetch = std::function<void(const QString &name, Fetched done)>;
    using Imported = std::function<void(bool ok, int added, int renamed, const QString &error)>;
    using Collected = std::function<void(bool ok, const osc::pwexport::Content &content, const QString &error)>;

    explicit PasswordStore(std::unique_ptr<SecretBackend> backend, QObject *parent = nullptr);
    ~PasswordStore() override;

    bool isPersistent() const;
    // Last failure; "password": the keychain, empty: another
    QString errorCode() const { return m_errorCode; }
    // Name of a password typed for one call
    static QString typedName();
    QStringList names() const;
    bool contains(const QString &name) const;
    // For every tab, until OmniSpool closes
    void addUnsaved(const NtagPassword &password);
    QStringList unsavedNames() const { return m_unsaved.keys(); }
    NtagPassword unsaved(const QString &name) const { return m_unsaved.value(name); }
    QStringList takenNames() const; // saved or not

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

    // Saved passwords and their tags; wiped after done
    void collect(const QStringList &names, Collected done);
    // Reason why the display device cannot store it
    static QString deviceNameProblem(const QString &name);
    // Why a new one cannot; empty: it can
    static QString nameProblem(const QString &name, const QStringList &taken);
    static QString digitsProblem(const QString &digits);
    static Question removeQuestion(const QString &name);
    // forDevice: a file the display device can open
    void exportTo(const QString &path, const QString &passphrase, Done done, bool forDevice = false,
                  bool overwrite = true);
    void importFrom(const QString &path, const QString &passphrase, Imported done);

signals:
    void changed();

private:
    struct CollectState;
    struct ImportState;

    void setNames(const QStringList &names);
    // Password names of a tag, by settings key
    QStringList linked(const QString &key) const;
    bool setLinked(const QString &key, const QStringList &names); // false: not saved
    QStringList linkedUids(QLatin1StringView group) const;
    void write(const NtagPassword &password, Done done);
    void collectNext(std::shared_ptr<CollectState> state);
    void addLinks(const QStringList &names, osc::pwexport::Content *content) const;
    void readSaved(std::shared_ptr<ImportState> state);
    void importNext(std::shared_ptr<ImportState> state);
    void finishImport(const std::shared_ptr<ImportState> &state);

    std::unique_ptr<SecretBackend> m_backend;
    QStringList m_sessionNames; // without system store
    QMap<QString, QStringList> m_sessionLinks;
    QString m_errorCode;
    QMap<QString, NtagPassword> m_unsaved;
};

#endif // PASSWORDSTORE_H
