#include "ntagprotectionbox.h"

#include "dialogasker.h"
#include "passworddialogs.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

NtagProtectionBox::NtagProtectionBox(PasswordStore *store, QWidget *parent, const QString &prefix)
    : QGroupBox(tr("Write protection"), parent)
    , m_store(store)
{
    auto *root = new QVBoxLayout(this);
    m_none = new QRadioButton(tr("None (tag stays writable)"), this);
    m_none->setObjectName(prefix + u"protectNone"_s);
    m_none->setChecked(true);
    m_password = new QRadioButton(tr("Password (writing needs the password, reversible)"), this);
    m_password->setObjectName(prefix + u"protectPassword"_s);
    m_lock = new QRadioButton(tr("Lock permanently (can never be changed again)"), this);
    m_lock->setObjectName(prefix + u"protectLock"_s);
    root->addWidget(m_none);
    root->addWidget(m_password);
    root->addWidget(m_lock);

    auto *row = new QHBoxLayout;
    m_combo = new QComboBox(this);
    m_combo->setObjectName(prefix + u"passwordCombo"_s);
    // Keep password names readable
    m_combo->setMinimumContentsLength(14);
    m_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_combo->setToolTip(tr("Used to protect the tag and to write already protected tags."));
    auto *create = new QPushButton(tr("New..."), this);
    create->setObjectName(prefix + u"passwordNew"_s);
    m_delete = new QPushButton(tr("Delete"), this);
    m_delete->setObjectName(prefix + u"passwordDelete"_s);
    row->addWidget(new QLabel(tr("Password:"), this));
    row->addWidget(m_combo, 1);
    row->addWidget(create);
    row->addWidget(m_delete);
    root->addLayout(row);

    m_note = new QLabel(this);
    m_note->setObjectName(prefix + u"protectionNote"_s);
    m_note->setWordWrap(true);
    root->addWidget(m_note);

    m_remove = new QPushButton(tr("Remove password from tag"), this);
    m_remove->setObjectName(prefix + u"removeProtection"_s);
    root->addWidget(m_remove, 0, Qt::AlignLeft);

    connect(create, &QPushButton::clicked, this, &NtagProtectionBox::createPassword);
    connect(m_delete, &QPushButton::clicked, this, &NtagProtectionBox::deletePassword);
    connect(m_remove, &QPushButton::clicked, this, &NtagProtectionBox::removeProtectionRequested);
    connect(m_combo, &QComboBox::currentIndexChanged, this, [this] {
        m_delete->setEnabled(isRemembered(selectedName()));
    });
    connect(m_store, &PasswordStore::changed, this, &NtagProtectionBox::refresh);
    refresh();
}

TagProtection NtagProtectionBox::mode() const
{
    if (m_password->isChecked())
        return TagProtection::Password;
    return m_lock->isChecked() ? TagProtection::Lock : TagProtection::None;
}

QString NtagProtectionBox::selectedName() const
{
    return m_combo->currentData().toString();
}

bool NtagProtectionBox::selectName(const QString &name)
{
    const int index = m_combo->findData(name);
    if (index >= 0)
        m_combo->setCurrentIndex(index);
    return index >= 0;
}

void NtagProtectionBox::selectForTag(const QString &uid)
{
    const QString saved = uid.isEmpty() ? QString() : m_store->passwordForUid(uid);
    if (saved.isEmpty() || !selectName(saved))
        return;
    //: %1 = name of the password
    emit logMessage(QCoreApplication::translate("OpenSpoolTab", "Saved password for this tag: \"%1\".").arg(saved));
}

bool NtagProtectionBox::isRemembered(const QString &name) const
{
    return !name.isEmpty() && m_store->contains(name);
}

void NtagProtectionBox::addSessionPassword(const NtagPassword &password)
{
    m_session.insert(password.name, password);
    refresh();
    selectName(password.name);
}

void NtagProtectionBox::fetch(const QString &name, PasswordStore::Fetched done)
{
    const auto it = m_session.constFind(name);
    if (it != m_session.cend())
        done(true, *it, {});
    else
        m_store->fetch(name, std::move(done));
}

void NtagProtectionBox::refresh()
{
    const QString current = selectedName();
    const QSignalBlocker blocker(m_combo);
    m_combo->clear();
    for (const QString &name : m_store->names())
        m_combo->addItem(name, name);
    for (auto it = m_session.cbegin(); it != m_session.cend(); ++it) {
        if (!m_store->contains(it.key()))
            m_combo->addItem(tr("%1 (this session only)").arg(it.key()), it.key());
    }
    if (!selectName(current))
        m_combo->setCurrentIndex(m_combo->count() > 0 ? 0 : -1);
    m_delete->setEnabled(isRemembered(selectedName()));
    m_note->setText(m_store->isPersistent()
                        ? tr("Remembered passwords are kept in the system password store.")
                        : tr("No system password store available: passwords are only kept "
                             "until OmniSpool is closed."));
}

void NtagProtectionBox::createPassword()
{
    QStringList taken = m_store->names();
    taken += m_session.keys();
    NewPasswordDialog dialog(taken, m_store->isPersistent(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const NtagPassword pw = dialog.password();
    if (!dialog.remember()) {
        addSessionPassword(pw);
        emit logMessage(tr("Password \"%1\" is only kept for this session.").arg(pw.name));
        return;
    }
    m_store->add(pw, [this, pw](bool ok, const QString &error) {
        if (!ok) {
            emit logMessage(error);
            return;
        }
        selectName(pw.name);
        emit logMessage(tr("Password \"%1\" saved in the system password store.").arg(pw.name));
    });
}

void NtagProtectionBox::deletePassword()
{
    const QString name = selectedName();
    if (!isRemembered(name))
        return;
    DialogAsker(this).ask(PasswordStore::removeQuestion(name), [this, name](bool yes) {
        if (!yes)
            return;
        m_store->remove(name, [this, name](bool ok, const QString &error) {
            emit logMessage(ok ? tr("Password \"%1\" deleted.").arg(name) : error);
        });
    });
}
