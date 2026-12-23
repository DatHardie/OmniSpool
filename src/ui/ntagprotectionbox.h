#ifndef NTAGPROTECTIONBOX_H
#define NTAGPROTECTIONBOX_H

#include "core/passwordstore.h"
#include "core/tagprotection.h"

#include <QGroupBox>
#include <QHash>

class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;

// Schutz je Schreibvorgang und Passwortauswahl
class NtagProtectionBox : public QGroupBox
{
    Q_OBJECT

public:
    // prefix: object names unique per window
    explicit NtagProtectionBox(PasswordStore *store, QWidget *parent = nullptr,
                               const QString &prefix = {});

    TagProtection mode() const;
    QString selectedName() const;
    bool selectName(const QString &name);
    // Saved password of a tag just read
    void selectForTag(const QString &uid);
    bool isRemembered(const QString &name) const;
    void addSessionPassword(const NtagPassword &password);
    void fetch(const QString &name, PasswordStore::Fetched done);
    // Needs the reader
    QPushButton *removeButton() const { return m_remove; }

signals:
    void removeProtectionRequested();
    void logMessage(const QString &text);

private:
    void refresh();
    void createPassword();
    void deletePassword();

    PasswordStore *m_store;
    QHash<QString, NtagPassword> m_session; // nicht gemerkte Passwoerter
    QRadioButton *m_none;
    QRadioButton *m_password;
    QRadioButton *m_lock;
    QComboBox *m_combo;
    QPushButton *m_remove;
    QPushButton *m_delete;
    QLabel *m_note;
};

#endif // NTAGPROTECTIONBOX_H
