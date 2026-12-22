#include "passworddialogs.h"

#include "core/exportcrypto.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

NewPasswordDialog::NewPasswordDialog(const QStringList &takenNames, bool storeAvailable,
                                     QWidget *parent)
    : QDialog(parent)
    , m_taken(takenNames)
{
    setWindowTitle(tr("New NTAG password"));
    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    m_name = new QLineEdit(this);
    m_name->setObjectName(u"newPasswordName"_s);
    m_name->setPlaceholderText(tr("e.g. Workshop"));
    m_hex = new QLineEdit(NtagPassword::generate(QString()).digits(), this);
    m_hex->setObjectName(u"newPasswordHex"_s);
    m_hex->setValidator(
        new QRegularExpressionValidator(QRegularExpression(u"[0-9A-Fa-f]{0,12}"_s), m_hex));
    auto *generate = new QPushButton(tr("Random"), this);
    generate->setObjectName(u"newPasswordRandom"_s);
    auto *hexRow = new QHBoxLayout;
    hexRow->addWidget(m_hex, 1);
    hexRow->addWidget(generate);
    form->addRow(tr("Name:"), m_name);
    form->addRow(tr("Password (12 hex digits):"), hexRow);
    root->addLayout(form);

    m_remember = new QCheckBox(tr("Remember in the system password store"), this);
    m_remember->setObjectName(u"newPasswordRemember"_s);
    m_remember->setEnabled(storeAvailable);
    if (!storeAvailable)
        m_remember->setToolTip(tr("No system password store available in this build."));
    root->addWidget(m_remember);

    m_hint = new QLabel(this);
    m_hint->setObjectName(u"newPasswordHint"_s);
    m_hint->setWordWrap(true);
    root->addWidget(m_hint);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    root->addWidget(buttons);

    connect(generate, &QPushButton::clicked, this, [this] {
        m_hex->setText(NtagPassword::generate(QString()).digits());
    });
    connect(m_name, &QLineEdit::textChanged, this, &NewPasswordDialog::validate);
    connect(m_hex, &QLineEdit::textChanged, this, &NewPasswordDialog::validate);
    connect(m_remember, &QCheckBox::toggled, this, &NewPasswordDialog::validate);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

NtagPassword NewPasswordDialog::password() const
{
    return NtagPassword::fromHex(m_name->text().trimmed(), m_hex->text());
}

bool NewPasswordDialog::remember() const
{
    return m_remember->isChecked();
}

void NewPasswordDialog::validate()
{
    const QString name = m_name->text().trimmed();
    QString problem;
    if (name.isEmpty())
        problem = tr("Enter a name.");
    else if (m_taken.contains(name))
        problem = tr("This name is already used.");
    else if (m_hex->text().size() != 8 && m_hex->text().size() != 12)
        problem = tr("The password needs 12 hex digits; with 8 the last four count as 0000.");
    m_ok->setEnabled(problem.isEmpty());
    if (!problem.isEmpty())
        m_hint->setText(problem);
    else if (remember())
        m_hint->setText(tr("The password is stored in the system password store."));
    else
        m_hint->setText(tr("Not remembered: write down all digits. Without them a protected "
                           "tag cannot be changed any more."));
}

PassphraseDialog::PassphraseDialog(Purpose purpose, QWidget *parent)
    : QDialog(parent)
    , m_purpose(purpose)
{
    setWindowTitle(purpose == Purpose::Export ? tr("Export NTAG passwords")
                                              : tr("Import NTAG passwords"));
    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    m_first = new QLineEdit(this);
    m_first->setObjectName(u"passphrase"_s);
    m_first->setEchoMode(QLineEdit::Password);
    form->addRow(tr("Export password:"), m_first);
    if (purpose == Purpose::Export) {
        m_second = new QLineEdit(this);
        m_second->setObjectName(u"passphraseRepeat"_s);
        m_second->setEchoMode(QLineEdit::Password);
        form->addRow(tr("Repeat:"), m_second);
        connect(m_second, &QLineEdit::textChanged, this, &PassphraseDialog::validate);
        m_device = new QCheckBox(tr("For the display device (LCDWIKI ES3C40P)"), this);
        m_device->setObjectName(u"exportForDevice"_s);
        connect(m_device, &QCheckBox::toggled, this, &PassphraseDialog::validate);
    }
    root->addLayout(form);
    if (m_device)
        root->addWidget(m_device);
    m_hint = new QLabel(this);
    m_hint->setObjectName(u"passphraseHint"_s);
    m_hint->setWordWrap(true);
    root->addWidget(m_hint);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    root->addWidget(buttons);
    connect(m_first, &QLineEdit::textChanged, this, &PassphraseDialog::validate);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

QString PassphraseDialog::passphrase() const
{
    return m_first->text();
}

bool PassphraseDialog::forDevice() const
{
    return m_device && m_device->isChecked();
}

void PassphraseDialog::validate()
{
    QString problem;
    if (m_purpose == Purpose::Export) {
        problem = exportcrypto::passphraseProblem(m_first->text(), forDevice());
        if (problem.isEmpty() && m_first->text() != m_second->text())
            problem = tr("The passwords do not match.");
    } else if (m_first->text().isEmpty()) {
        problem = tr("Enter the export password.");
    }
    m_ok->setEnabled(problem.isEmpty());
    m_hint->setText(problem.isEmpty() && m_purpose == Purpose::Export
                        ? forDevice()
                            //: %1 = folder on the microSD card
                            ? tr("Copy the file to the folder %1 of the microSD card. It is easier to crack than a "
                                 "normal export: choose a long password and delete the file after the import.")
                                  .arg(u"OmniSpool/passwords"_s)
                            : tr("Without this password the export file cannot be opened.")
                        : problem);
    // The hints differ in length
    if (isVisible())
        resize(width(), std::max(height(), layout()->totalHeightForWidth(width())));
}

SendPasswordsDialog::SendPasswordsDialog(const QStringList &names, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Send passwords to the display device"));
    auto *root = new QVBoxLayout(this);
    auto *text = new QLabel(tr("The passwords go to the device over the USB cable in clear text. The device saves "
                               "them encrypted, the key is on its microSD card: anyone who has the device and the "
                               "card can read them."), this);
    text->setWordWrap(true);
    root->addWidget(text);
    m_list = new QListWidget(this);
    m_list->setObjectName(u"passwordList"_s);
    for (const QString &name : names) {
        auto *item = new QListWidgetItem(name, m_list);
        const QString problem = PasswordStore::deviceNameProblem(name);
        item->setFlags(problem.isEmpty() ? Qt::ItemIsEnabled | Qt::ItemIsUserCheckable : Qt::NoItemFlags);
        item->setCheckState(Qt::Unchecked);
        item->setToolTip(problem);
    }
    root->addWidget(m_list);
    m_all = new QCheckBox(tr("Select all"), this);
    m_all->setObjectName(u"selectAll"_s);
    root->addWidget(m_all);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    m_ok->setText(tr("Send"));
    root->addWidget(buttons);
    connect(m_all, &QCheckBox::clicked, this, [this](bool on) {
        for (int i = 0; i < m_list->count(); ++i) {
            if (m_list->item(i)->flags() & Qt::ItemIsEnabled)
                m_list->item(i)->setCheckState(on ? Qt::Checked : Qt::Unchecked);
        }
    });
    connect(m_list, &QListWidget::itemChanged, this, &SendPasswordsDialog::validate);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

QStringList SendPasswordsDialog::selected() const
{
    QStringList names;
    for (int i = 0; i < m_list->count(); ++i) {
        if (m_list->item(i)->checkState() == Qt::Checked)
            names << m_list->item(i)->text();
    }
    return names;
}

void SendPasswordsDialog::validate()
{
    int possible = 0;
    for (int i = 0; i < m_list->count(); ++i)
        possible += bool(m_list->item(i)->flags() & Qt::ItemIsEnabled);
    const qsizetype count = selected().size();
    m_ok->setEnabled(count > 0);
    m_all->setEnabled(possible > 0);
    m_all->setChecked(possible > 0 && count == possible);
}
