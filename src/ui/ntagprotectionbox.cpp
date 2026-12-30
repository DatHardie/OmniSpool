#include "ntagprotectionbox.h"

#include "passworddialogs.h"
#include "uihelpers.h"
#include "widgets.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

NtagProtectionBox::NtagProtectionBox(PasswordStore *store, QWidget *parent, const QString &prefix)
    : QWidget(parent)
    , m_store(store)
{
    auto *root = new QVBoxLayout(this);
    root->setSpacing(8);
    m_mode = new QComboBox(this);
    m_mode->setObjectName(prefix + u"protectMode"_s);
    m_mode->addItem(tr("None"), int(TagProtection::None));
    m_mode->addItem(tr("Password (reversible)"), int(TagProtection::Password));
    m_mode->addItem(tr("Lock permanently"), int(TagProtection::Lock));
    m_mode->setItemData(2, tr("The tag can never be changed again."), Qt::ToolTipRole);
    root->addWidget(ui::labelled(tr("Write protection"), m_mode, this));

    auto *row = new QHBoxLayout;
    row->setSpacing(8);
    m_combo = ui::cutCombo(this);
    m_combo->setObjectName(prefix + u"passwordCombo"_s);
    m_combo->setPlaceholderText(tr("No password yet"));
    m_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_combo->setMinimumContentsLength(8);
    m_combo->setAccessibleName(tr("Password"));
    m_combo->setToolTip(tr("Used to protect the tag and to write already protected tags."));
    QPushButton *create = ui::iconButton(ui::Icon::Add, tr("New password..."), this);
    create->setObjectName(prefix + u"passwordNew"_s);
    row->addWidget(m_combo, 1);
    row->addWidget(create);
    m_row = ui::labelled(tr("Password"), row, this);
    root->addWidget(m_row);

    m_note = ui::mutedLabel({}, this);
    m_note->setObjectName(prefix + u"protectionNote"_s);
    m_note->setWordWrap(true);
    root->addWidget(m_note);

    m_remove = ui::linkButton(tr("Remove password from tag"), this);
    m_remove->setObjectName(prefix + u"removeProtection"_s);
    root->addWidget(m_remove, 0, Qt::AlignLeft);

    connect(create, &QPushButton::clicked, this, &NtagProtectionBox::createPassword);
    connect(m_remove, &QPushButton::clicked, this, &NtagProtectionBox::removeProtectionRequested);
    connect(m_mode, &QComboBox::currentIndexChanged, this, &NtagProtectionBox::showSelected);
    connect(m_combo, &QComboBox::currentIndexChanged, this, [this] {
        m_digitsShown = false;
        showSelected();
    });
    // Queued: the new text replaces the link
    connect(m_note, &QLabel::linkActivated, this, [this] {
        m_digitsShown = true;
        showSelected();
    }, Qt::QueuedConnection);
    connect(m_store, &PasswordStore::changed, this, &NtagProtectionBox::refresh);
    refresh();
}

TagProtection NtagProtectionBox::mode() const
{
    return TagProtection(m_mode->currentData().toInt());
}

void NtagProtectionBox::setMode(TagProtection mode)
{
    m_mode->setCurrentIndex(m_mode->findData(int(mode)));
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
    m_store->addUnsaved(password);
    selectName(password.name);
}

void NtagProtectionBox::fetch(const QString &name, PasswordStore::Fetched done)
{
    const NtagPassword unsaved = m_store->unsaved(name);
    // The write calls this name saved
    if (unsaved.isValid() && !m_store->contains(name))
        done(true, unsaved, {});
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
    for (const QString &name : m_store->unsavedNames()) {
        if (!m_store->contains(name))
            m_combo->addItem(name, name);
    }
    if (!selectName(current))
        m_combo->setCurrentIndex(m_combo->count() > 0 ? 0 : -1);
    if (selectedName() != current)
        m_digitsShown = false;
    showSelected();
}

void NtagProtectionBox::showSelected()
{
    const QString name = selectedName();
    const bool saved = isRemembered(name);
    const NtagPassword unsaved = m_store->unsaved(name);
    const bool session = !saved && unsaved.isValid();
    // Tags already protected need theirs, too
    const bool needed = mode() == TagProtection::Password || m_combo->count() > 0;
    m_row->setVisible(needed);
    m_remove->setVisible(m_combo->count() > 0);
    m_note->setVisible(needed && (session || !m_store->isPersistent()));
    // A plain note takes no keyboard focus
    m_note->setTextInteractionFlags(session ? Qt::TextBrowserInteraction : Qt::NoTextInteraction);
    if (!session) {
        m_note->setText(tr("Passwords are only kept until OmniSpool is closed."));
        return;
    }
    const QString digits = m_digitsShown ? unsaved.digits()
                                         : u"<a href=\"digits\">%1</a>"_s.arg(tr("Show digits"));
    m_note->setText(tr("This password is only kept until OmniSpool is closed.") + u' ' + digits);
}

void NtagProtectionBox::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    // The link takes its color only once
    if (event->type() == QEvent::PaletteChange && m_note) {
        m_note->clear();
        showSelected();
    }
}

void NtagProtectionBox::createPassword()
{
    askNewPassword(
        m_store, this, [this](const QString &name) { selectName(name); },
        [this](const QString &error) { emit logMessage(error); });
}
