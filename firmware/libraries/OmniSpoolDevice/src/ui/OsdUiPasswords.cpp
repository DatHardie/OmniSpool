#include "OsdUi.h"
#include "OsdWidgets.h"

#include <algorithm>
#include <utility>

// Pages of the saved tag passwords
namespace osd::ui {

namespace {

using texts::render;
using State = Secrets::State;
using Work = PasswordFilesView::State;

constexpr std::size_t MaxPassphrase = osc::pwexport::MaxDevicePassphrase;
constexpr std::size_t MaxPasswordName = 30; // letters

osc::Question keyQuestion()
{
    osc::Question q;
    q.title = OSC_TR("OsdUi", "Save tag passwords?");
    //: %1 = file on the microSD card
    q.text = OSC_TR("OsdUi", "The tag passwords are encrypted with a new key. The key is saved on the microSD card: %1. "
                             "Copy this file to a safe place; without it, saved passwords are lost.\n\nWithout the "
                             "card, the device cannot use them. Anyone who has the device and the card can read them.")
                 .arg(Secrets::KeyPath);
    return q;
}

// The record was read; nothing opens it now
bool isLocked(State state)
{
    return state == State::NoKey || state == State::OtherKey || state == State::BadKey || state == State::Damaged;
}

} // namespace

osc::Question Ui::passwordKeyQuestion() const
{
    osc::Question q = keyQuestion();
    if ((m_hooks.wifi && m_hooks.wifi->hasRecord()) || (m_hooks.spoolman && m_hooks.spoolman->hasRecord()))
        q.text = osc::Text("", "%1\n\n%2").arg(q.text).arg(
            OSC_TR("OsdUi", "Saved Wi-Fi and Spoolman data still need the card used so far."));
    return q;
}

// The key of another card stays important
osc::Question Ui::withPasswordHint(osc::Question q) const
{
    if (m_hooks.passwords && m_hooks.passwords->stored())
        q.text = osc::Text("", "%1\n\n%2").arg(q.text).arg(
            OSC_TR("OsdUi", "The saved tag passwords still need the card used so far. Keep it."));
    return q;
}

osc::Text Ui::pcHint()
{
    return OSC_TR("OsdUi", "Only accept this if you have just started it in OmniSpool on the PC.");
}

// ---- List

// Names and numbers only
void Ui::loadTagPasswords()
{
    Passwords &passwords = *m_hooks.passwords;
    m_tagPasswords.clear();
    m_passwordsState = passwords.open();
    for (const Passwords::Entry &entry : passwords.entries())
        m_tagPasswords.push_back({entry.password.name, passwords.tags(entry.password.name), entry.backedUp});
    passwords.close();
}

std::string Ui::passwordDetail(const TagPassword &p)
{
    return render(p.backedUp ? OSC_TR("OsdUi", "Tags: %1").arg(p.tags)
                             : OSC_TR("OsdUi", "Tags: %1 · not exported yet").arg(p.tags));
}

void Ui::openTagPasswords()
{
    osc::wipe(&m_text);
    osc::wipe(&m_passphrase);
    m_removed = {};
    m_hooks.passwordFiles->finish();
    loadTagPasswords();
    m_session.checkAgain();
    open(Page::TagPasswords);
}

void Ui::tagPasswordsScreen()
{
    const std::string title = render(OSC_TR("OsdUi", "Tag passwords"));
    const Action back = [this] { open(Page::Settings); };
    const std::string importText = render(OSC_TR("OsdUi", "Import"));
    if (m_passwordsState != State::Ok || m_tagPasswords.empty()) {
        const bool good = m_passwordsState == State::Ok;
        statusBar();
        header(title, back);
        emblem(88, good ? Tone::Neutral : Tone::Warning, good ? LV_SYMBOL_SD_CARD : LV_SYMBOL_WARNING,
               render(good ? OSC_TR("OsdUi", "None saved") : OSC_TR("OsdUi", "Not available")));
        lv_obj_t *area = scrollArea(m_screen, 12, 232, 304, 100);
        const osc::Text text = !good ? Passwords::text(m_passwordsState)
            : OSC_TR("OsdUi", "Connect the display to the PC with the USB cable. In OmniSpool open the settings and "
                              "click “Passwords” under “Send to the display”.");
        lv_obj_set_style_text_align(label(area, 4, 0, 288, render(text), Size::Small, color::Text), LV_TEXT_ALIGN_CENTER, 0);
        if (isLocked(m_passwordsState))
            tapped(button(m_screen, 12, 340, 296, 56, render(OSC_TR("OsdUi", "Delete all")), color::Raised), [this] {
                m_passwordRow = -1;
                open(Page::TagPasswordDelete);
            });
        actionButton(0, 1, good ? importText : render(OSC_TR("OsdUi", "Try again")), color::Primary,
                     [this, good] { good ? openPasswordFiles() : openTagPasswords(); });
        return;
    }
    statusBar();
    header(title, back);
    const auto fill = [this](int index, List::Row *r) {
        const TagPassword &p = m_tagPasswords[static_cast<std::size_t>(index)];
        r->name = p.name;
        r->detail = passwordDetail(p);
    };
    m_list = std::make_unique<List>(m_screen, 92, 312, fill, [this](int index) {
        m_pending = [this, index] {
            m_passwordRow = index;
            open(Page::TagPassword);
        };
    });
    m_list->setCount(static_cast<int>(m_tagPasswords.size()), 0);
    actionButton(0, 2, importText, color::Raised, [this] { openPasswordFiles(); });
    actionButton(1, 2, render(OSC_TR("OsdUi", "Export")), color::Primary, [this] { openPassphrase(Page::PasswordExport); });
}

void Ui::tagPasswordScreen()
{
    const TagPassword &p = m_tagPasswords[static_cast<std::size_t>(m_passwordRow)];
    statusBar();
    header(p.name, [this] { openTagPasswords(); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 240);
    //: tags that have this password
    row(list, 0, 56, render(OSC_TR("OsdUi", "Tags")), std::to_string(p.tags), false, {});
    row(list, 56, 56, render(OSC_TR("OsdUi", "Exported")),
        render(p.backedUp ? OSC_TR("OsdUi", "Yes") : OSC_TR("OsdUi", "No")), false, {});
    actionButton(0, 1, render(OSC_TR("OsdUi", "Delete")), color::Raised, [this] { open(Page::TagPasswordDelete); });
}

// Row -1: all, not readable now
void Ui::tagPasswordDeleteScreen()
{
    osc::Question q;
    q.kind = osc::Question::Kind::Warning;
    q.acceptText = OSC_TR("OsdUi", "Delete");
    if (m_passwordRow < 0) {
        q.title = OSC_TR("OsdUi", "Delete all?");
        q.text = OSC_TR("OsdUi", "Deletes all tag passwords saved in this device. Tags with one of them stay protected: "
                                 "nobody can write or reset them without the password.");
        q.checkText = m_passwordsState == State::Damaged
            ? OSC_TR("OsdMode", "I know that this cannot be undone.")
            : OSC_TR("OsdUi", "I do not have the right card or key file any more.");
    } else {
        const TagPassword &p = m_tagPasswords[static_cast<std::size_t>(m_passwordRow)];
        q.title = OSC_TR("OsdUi", "Delete password?");
        const osc::Text text = OSC_TR("OsdUi", "“%1”, known tags: %2. Tags with this password stay protected: nobody "
                                               "can write or reset them without it.").arg(p.name).arg(p.tags);
        q.text = p.backedUp ? text
            : osc::Text("", "%1\n\n%2").arg(text).arg(OSC_TR("OsdUi", "This password has not been exported yet."));
        q.checkText = OSC_TR("OsdUi", "I have this password elsewhere or do not need it.");
    }
    questionScreen(q, [this](bool yes) {
        if (!yes)
            return m_passwordRow < 0 ? openTagPasswords() : open(Page::TagPassword);
        Passwords &passwords = *m_hooks.passwords;
        if (m_passwordRow < 0) {
            passwords.eraseAll();
            return openTagPasswords();
        }
        State state = passwords.open();
        if (state == State::Ok)
            state = passwords.remove(m_tagPasswords[static_cast<std::size_t>(m_passwordRow)].name);
        openTagPasswords(); // reads and closes it again
        if (state != State::Ok)
            m_passwordsState = state;
    });
}

// ---- For the tag to write

void Ui::openPasswordChoice()
{
    osc::wipe(&m_text);
    loadTagPasswords();
    if (m_passwordsState == State::Ok && m_session.lacksPasswords())
        m_session.checkAgain();
    open(Page::PasswordChoice);
}

// Emblem, reason and the way to try again
void Ui::passwordsUnavailable()
{
    emblem(88, Tone::Warning, LV_SYMBOL_WARNING, render(OSC_TR("OsdUi", "Not available")));
    lv_obj_t *area = scrollArea(m_screen, 12, 232, 304, 100);
    lv_obj_set_style_text_align(label(area, 4, 0, 288, render(Passwords::text(m_passwordsState)), Size::Small, color::Text),
                                LV_TEXT_ALIGN_CENTER, 0);
}

void Ui::passwordChoiceScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Password")), [this] { open(Page::Protection); });
    if (m_passwordsState != State::Ok) {
        passwordsUnavailable();
        actionButton(0, 1, render(OSC_TR("OsdUi", "Try again")), color::Primary, [this] { openPasswordChoice(); });
        return;
    }
    const auto fill = [this](int index, List::Row *r) {
        if (index == 0) {
            r->name = render(OSC_TR("OsdUi", "New random password ..."));
            return;
        }
        const TagPassword &p = m_tagPasswords[static_cast<std::size_t>(index - 1)];
        r->name = p.name;
        r->detail = passwordDetail(p);
        r->selected = m_protection == osc::TagProtection::Password && p.name == m_passwordName;
    };
    m_list = std::make_unique<List>(m_screen, 92, 388, fill, [this](int index) {
        m_pending = [this, index] {
            if (index == 0) {
                std::string name;
                for (int i = 1; name.empty() || isTaken(name); ++i)
                    //: default name, %1 = number
                    name = render(OSC_TR("OsdUi", "Password %1").arg(i));
                m_mismatch = false;
                return openInput(Page::PasswordName, std::move(name), Keys::Layout::Letters);
            }
            m_protection = osc::TagProtection::Password;
            m_passwordName = m_tagPasswords[static_cast<std::size_t>(index - 1)].name;
            open(Page::Form);
        };
    });
    m_list->setCount(static_cast<int>(m_tagPasswords.size()) + 1, 0);
}

bool Ui::isTaken(const std::string &name) const
{
    return std::any_of(m_tagPasswords.begin(), m_tagPasswords.end(), [&name](const TagPassword &p) { return p.name == name; });
}

void Ui::passwordNameScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "New password")), [this] { openPasswordChoice(); });
    field(92, 296, render(OSC_TR("OsdUi", "Name")), {});
    label(m_screen, 16, 146, 288,
          render(m_mismatch ? OSC_TR("OsdUi", "This name is taken.")
                            : OSC_TR("OsdUi", "The device does not show the password. Export it later, so that "
                                              "there is a copy.")),
          Size::Small, m_mismatch ? color::Warning : color::Muted);
    keys(MaxPasswordName, [this] { return osc::pwexport::isDeviceName(m_text); }, [this] {
        m_mismatch = isTaken(m_text);
        m_stale = true;
        if (m_mismatch)
            return;
        m_newName = m_text;
        createPassword(false);
    });
}

void Ui::createPassword(bool createKey)
{
    Passwords &passwords = *m_hooks.passwords;
    m_passwordsState = passwords.open();
    if (m_passwordsState == State::Ok)
        m_passwordsState = passwords.create(m_newName, createKey);
    passwords.close();
    if (m_passwordsState != State::Ok)
        return open(Page::PasswordCreate);
    m_protection = osc::TagProtection::Password;
    m_passwordName = m_newName;
    open(Page::Form);
}

// The key question, or why it failed
void Ui::passwordCreateScreen()
{
    const Action back = [this] { openInput(Page::PasswordName, m_newName, Keys::Layout::Letters); };
    if (m_passwordsState == State::NoKey && !m_hooks.passwords->stored())
        return questionScreen(passwordKeyQuestion(), [this, back](bool yes) { yes ? createPassword(true) : back(); });
    statusBar();
    header(render(OSC_TR("OsdUi", "New password")), back);
    passwordsUnavailable();
    actionButton(0, 1, render(OSC_TR("OsdUi", "Try again")), color::Primary, [this] { createPassword(false); });
}

// ---- Import and export

void Ui::openPasswordFiles()
{
    m_filesError = m_hooks.passwordFiles->list(&m_passwordFiles);
    open(Page::PasswordFiles);
}

void Ui::passwordFilesScreen()
{
    const std::string title = render(OSC_TR("OsdUi", "Import"));
    const Action back = [this] { openTagPasswords(); };
    if (m_passwordFiles.empty()) {
        const bool good = m_filesError.isEmpty();
        statusBar();
        header(title, back);
        emblem(88, good ? Tone::Neutral : Tone::Warning, good ? LV_SYMBOL_SD_CARD : LV_SYMBOL_WARNING,
               render(good ? OSC_TR("OsdUi", "No export file") : OSC_TR("OsdUi", "Not available")));
        lv_obj_t *area = scrollArea(m_screen, 12, 232, 304, 168);
        const osc::Text text = !good ? m_filesError
            //: %1 = folder on the microSD card
            : OSC_TR("OsdUi", "Export the passwords in OmniSpool for the display device and copy the file to %1 on the "
                              "microSD card.").arg(PasswordFiles::Dir);
        lv_obj_set_style_text_align(label(area, 4, 0, 288, render(text), Size::Small, color::Text), LV_TEXT_ALIGN_CENTER, 0);
        actionButton(0, 1, render(OSC_TR("OsdUi", "Try again")), color::Primary, [this] { openPasswordFiles(); });
        return;
    }
    const auto fill = [this](int index, List::Row *r) {
        r->name = shownName(m_passwordFiles[static_cast<std::size_t>(index)]);
    };
    collectionList(title, render(OSC_TR("OsdUi", "Export file")), back, static_cast<int>(m_passwordFiles.size()), fill,
                   [this](int index) {
                       m_passwordFile = m_passwordFiles[static_cast<std::size_t>(index)];
                       openPassphrase(Page::PasswordImport);
                   });
}

void Ui::openPassphrase(Page page)
{
    m_visible = false;
    m_mismatch = false;
    osc::wipe(&m_text);
    m_text.reserve(MaxPassphrase + 1); // no copies while it grows
    openInput(page, std::move(m_text), Keys::Layout::Letters);
}

void Ui::passwordImportScreen()
{
    statusBar();
    header(shownName(m_passwordFile), [this] {
        osc::wipe(&m_text);
        openPasswordFiles();
    });
    passwordField(92);
    label(m_screen, 16, 150, 288, render(OSC_TR("OsdUi", "Export password of this file")), Size::Small, color::Muted);
    keys(MaxPassphrase, [this] { return m_text.size() >= osc::pwexport::MinPassphrase; }, [this] {
        m_hooks.passwordFiles->importFile(m_passwordFile, m_text);
        osc::wipe(&m_text);
        open(Page::PasswordWork);
    });
}

void Ui::passwordExportScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Export")), [this] { openTagPasswords(); });
    passwordField(92);
    label(m_screen, 16, 146, 288, render(OSC_TR("OsdUi", "Export password, at least 12 characters. Without it, nobody "
                                                         "can open the file.")), Size::Small, color::Muted);
    tapped(button(m_screen, 12, 190, 296, 42, render(OSC_TR("OsdUi", "Suggest one to write down")), color::Raised), [this] {
        const Secret text(m_hooks.passwordFiles->suggest());
        if (text.bytes.empty())
            return;
        openPassphrase(Page::PasswordExport);
        m_text = text.bytes; // into the reserved memory
        m_visible = true;
    });
    keys(MaxPassphrase, [this] { return osc::pwexport::isDevicePassphrase(m_text); }, [this] {
        m_passphrase.reserve(MaxPassphrase + 1);
        m_passphrase = m_text;
        openPassphrase(Page::PasswordRepeat);
    });
}

void Ui::passwordRepeatScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Export")), [this] {
        osc::wipe(&m_passphrase);
        openPassphrase(Page::PasswordExport);
    });
    passwordField(92);
    label(m_screen, 16, 150, 288, render(m_mismatch ? OSC_TR("OsdUi", "Not the same export password. Correct it or go back.")
                                                    : OSC_TR("OsdUi", "Enter the export password again")),
          Size::Small, m_mismatch ? color::Warning : color::Muted);
    keys(MaxPassphrase, [this] { return osc::pwexport::isDevicePassphrase(m_text); }, [this] {
        if (m_text != m_passphrase) {
            m_mismatch = true;
            m_stale = true;
            return;
        }
        osc::wipe(&m_text);
        m_hooks.passwordFiles->exportAll(m_passphrase);
        osc::wipe(&m_passphrase);
        open(Page::PasswordWork);
    });
}

bool Ui::asksTransfer() const
{
    return m_hooks.transfer && m_hooks.transfer->asks() != Transfer::Asks::Nothing;
}

void Ui::transferScreen()
{
    if (m_hooks.transfer->isServer())
        return serverTransferScreen();
    osc::Question q = passwordKeyQuestion();
    if (m_hooks.transfer->asks() == Transfer::Asks::Save) {
        const std::vector<std::string> names = m_hooks.transfer->names();
        q = {};
        q.title = OSC_TR("OsdUi", "Passwords from the PC");
        q.text = names.size() == 1 ? OSC_TR("OsdUi", "Save this tag password on the device?")
                                   : OSC_TR("OsdUi", "Save these %1 tag passwords on the device?").arg(names.size());
        std::string list;
        for (const std::string &name : names)
            list += "\n• " + name;
        q.text = osc::Text("", "%1\n\n%2\n%3").arg(q.text).arg(pcHint()).arg(list);
        q.acceptText = OSC_TR("OsdUi", "Save");
    }
    questionScreen(q, [this](bool yes) {
        m_hooks.transfer->answer(yes);
        if (m_page == Page::TagPasswords || m_page == Page::TagPassword || m_page == Page::TagPasswordDelete
            || m_page == Page::PasswordChoice || m_page == Page::PasswordName || m_page == Page::PasswordCreate)
            loadTagPasswords(); // new ones come last
        // The card may be gone: says why
        if ((m_page == Page::TagPassword || m_page == Page::TagPasswordDelete)
            && m_passwordRow >= static_cast<int>(m_tagPasswords.size()))
            m_page = Page::TagPasswords;
        if (m_page == Page::PasswordCreate && m_passwordsState == Secrets::State::Ok)
            openInput(Page::PasswordName, m_newName, Keys::Layout::Letters); // saves it on OK
    });
}

void Ui::passwordWorkScreen()
{
    PasswordFiles &files = *m_hooks.passwordFiles;
    const PasswordFilesView &view = files.view();
    if (view.state == Work::AskKey) {
        return questionScreen(passwordKeyQuestion(), [this](bool yes) {
            m_hooks.passwordFiles->answerKey(yes);
            if (!yes)
                openTagPasswords();
        });
    }
    const bool working = view.state == Work::Working, done = view.state == Work::Done;
    statusBar();
    emblem(64, done ? Tone::Good : working ? Tone::Neutral : Tone::Warning,
           done ? LV_SYMBOL_OK : working ? LV_SYMBOL_REFRESH : LV_SYMBOL_WARNING,
           render(done            ? OSC_TR("OsdUi", "Done")
                  : !working      ? OSC_TR("OsdUi", "Not done")
                  : view.exporting ? OSC_TR("OsdUi", "Encrypting ...")
                                   : OSC_TR("OsdUi", "Decrypting ...")));
    std::string text = render(view.message);
    if (done && view.exporting)
        //: %1 = path of a file
        text += '\n' + render(OSC_TR("OsdUi", "File on the microSD card: %1. Copy it to a safe place.")
                                  .arg(std::string(PasswordFiles::Dir) + '/' + view.file));
    if (!m_removed.isEmpty())
        text += '\n' + render(m_removed);
    lv_obj_t *area = scrollArea(m_screen, 12, 212, 304, 120);
    lv_obj_set_style_text_align(label(area, 4, 0, 288, text, Size::Small, color::Text), LV_TEXT_ALIGN_CENTER, 0);
    if (working)
        return;
    if (done && !view.exporting && m_removed.isEmpty())
        tapped(button(m_screen, 12, 340, 296, 56, render(OSC_TR("OsdUi", "Delete the file")), color::Raised), [this] {
            m_removed = m_hooks.passwordFiles->removeFile() ? OSC_TR("OsdUi", "The file is deleted.")
                                                            : OSC_TR("OsdUi", "The file could not be deleted.");
            m_stale = true;
        });
    const Action leave = [this] { openTagPasswords(); };
    if (!done && view.wrongPassphrase) {
        actionButton(0, 2, render(OSC_TR("OsdUi", "Back")), color::Raised, leave);
        actionButton(1, 2, render(OSC_TR("OsdUi", "Enter again")), color::Primary,
                     [this] { openPassphrase(Page::PasswordImport); });
        return;
    }
    actionButton(0, 1, "OK", color::Primary, leave);
}

} // namespace osd::ui
