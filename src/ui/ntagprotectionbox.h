#ifndef NTAGPROTECTIONBOX_H
#define NTAGPROTECTIONBOX_H

#include "core/passwordstore.h"
#include "core/tagprotection.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;

// Protection per write and choice of password
class NtagProtectionBox : public QWidget
{
    Q_OBJECT

public:
    // prefix: object names unique per window
    explicit NtagProtectionBox(PasswordStore *store, QWidget *parent = nullptr,
                               const QString &prefix = {});

    TagProtection mode() const;
    void setMode(TagProtection mode);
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

protected:
    void changeEvent(QEvent *event) override;

private:
    void refresh();
    void showSelected();
    void createPassword();

    PasswordStore *m_store;
    QComboBox *m_mode;
    QWidget *m_row;
    QComboBox *m_combo;
    QPushButton *m_remove;
    QLabel *m_note = nullptr;
    bool m_digitsShown = false; // of the chosen session password
};

#endif // NTAGPROTECTIONBOX_H
