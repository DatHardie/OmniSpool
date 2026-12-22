#ifndef PASSWORDDIALOGS_H
#define PASSWORDDIALOGS_H

#include "core/passwordstore.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

// Neues NTAG-Passwort: Name, 8 Hex-Zeichen, Merken nur auf Wunsch
class NewPasswordDialog : public QDialog
{
    Q_OBJECT

public:
    NewPasswordDialog(const QStringList &takenNames, bool storeAvailable, QWidget *parent = nullptr);

    NtagPassword password() const;
    bool remember() const;

private:
    void validate();

    QStringList m_taken;
    QLineEdit *m_name;
    QLineEdit *m_hex;
    QCheckBox *m_remember;
    QLabel *m_hint;
    QPushButton *m_ok;
};

// Passwort fuer den verschluesselten Export/Import
class PassphraseDialog : public QDialog
{
    Q_OBJECT

public:
    enum class Purpose { Export, Import };

    explicit PassphraseDialog(Purpose purpose, QWidget *parent = nullptr);

    QString passphrase() const;
    bool forDevice() const;

private:
    void validate();

    Purpose m_purpose;
    QLineEdit *m_first;
    QLineEdit *m_second = nullptr;
    QCheckBox *m_device = nullptr;
    QLabel *m_hint;
    QPushButton *m_ok;
};

// Saved passwords for the display device
class SendPasswordsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SendPasswordsDialog(const QStringList &names, QWidget *parent = nullptr);

    QStringList selected() const;

private:
    void validate();

    QListWidget *m_list;
    QCheckBox *m_all;
    QPushButton *m_ok;
};

#endif // PASSWORDDIALOGS_H
