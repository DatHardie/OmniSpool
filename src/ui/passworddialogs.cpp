#include "passworddialogs.h"

#include "core/exportcrypto.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

NewPasswordDialog::NewPasswordDialog(const QStringList &takenNames, bool storeAvailable,
                                     QWidget *parent)
    : QDialog(parent)
    , m_taken(takenNames)
{
    setWindowTitle(tr("New NTAG password"));
    const NtagPassword random = NtagPassword::generate(QString());
    m_pack = random.pack;

    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    m_name = new QLineEdit(this);
    m_name->setObjectName(u"newPasswordName"_s);
    m_name->setPlaceholderText(tr("e.g. Workshop"));
    m_hex = new QLineEdit(QString::fromLatin1(random.pwd.toHex().toUpper()), this);
    m_hex->setObjectName(u"newPasswordHex"_s);
    m_hex->setValidator(
        new QRegularExpressionValidator(QRegularExpression(u"[0-9A-Fa-f]{0,8}"_s), m_hex));
    auto *generate = new QPushButton(tr("Random"), this);
    generate->setObjectName(u"newPasswordRandom"_s);
    auto *hexRow = new QHBoxLayout;
    hexRow->addWidget(m_hex, 1);
    hexRow->addWidget(generate);
    form->addRow(tr("Name:"), m_name);
    form->addRow(tr("Password (8 hex digits):"), hexRow);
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
        const NtagPassword pw = NtagPassword::generate(QString());
        m_hex->setText(QString::fromLatin1(pw.pwd.toHex().toUpper()));
        m_pack = pw.pack;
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
    return {m_name->text().trimmed(), QByteArray::fromHex(m_hex->text().toLatin1()), m_pack};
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
    else if (m_hex->text().size() != 8)
        problem = tr("The password needs exactly 8 hex digits (4 bytes).");
    m_ok->setEnabled(problem.isEmpty());
    if (!problem.isEmpty())
        m_hint->setText(problem);
    else if (remember())
        m_hint->setText(tr("The password is stored in the system password store."));
    else
        m_hint->setText(tr("Not remembered: write the password down. Without it a protected "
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
    }
    root->addLayout(form);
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

void PassphraseDialog::validate()
{
    QString problem;
    if (m_purpose == Purpose::Export) {
        if (m_first->text().size() < exportcrypto::MinPassphraseLength)
            problem = tr("At least %1 characters.").arg(exportcrypto::MinPassphraseLength);
        else if (m_first->text() != m_second->text())
            problem = tr("The passwords do not match.");
    } else if (m_first->text().isEmpty()) {
        problem = tr("Enter the export password.");
    }
    m_ok->setEnabled(problem.isEmpty());
    m_hint->setText(problem.isEmpty() && m_purpose == Purpose::Export
                        ? tr("Without this password the export file cannot be opened.")
                        : problem);
}
