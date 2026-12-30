#include "OsdFormat.h"
#include "OsdUi.h"
#include "OsdWidgets.h"

#include <OscProtocol.h>

#include <algorithm>
#include <optional>
#include <utility>

// Pages for Spoolman
namespace osd::ui {

namespace {

using texts::render;
using State = SpoolmanView::State;
using Job = SpoolmanView::Action;

constexpr int ArchivedRow = OwnRow;

osc::Question keyQuestion()
{
    osc::Question q;
    q.title = OSC_TR("OsdUi", "Save this server?");
    //: %1 = file on the microSD card
    q.text = OSC_TR("OsdUi", "The key for it is saved on the microSD card: %1. Copy this file to a safe place; "
                             "without it, saved passwords are lost.\n\nWithout the card, the server is not "
                             "known after a restart. Anyone who has the device and the card can read the "
                             "password.").arg(Secrets::KeyPath);
    return q;
}

bool isUnreachable(const SpoolmanView &view)
{
    return view.code == "offline" || view.code == "network" || view.code == "timeout";
}

osc::Text spoolText(int id)
{
    return OSC_TR("OsdUi", "spool %1").arg("#" + std::to_string(id));
}

std::string grams(double weight)
{
    return std::to_string(static_cast<long>(weight + 0.5)) + " g";
}

} // namespace

bool Ui::isSpoolmanPage() const
{
    return m_page == Page::Spools || m_page == Page::Spool || m_page == Page::SpoolmanResult
        || m_page == Page::SpoolmanSettings;
}

void Ui::spoolmanChanged()
{
    m_spoolmanRevision = m_hooks.spoolman->revision();
    if (m_process || asksTransfer())
        return;
    if (m_page == Page::Spools && m_list && showsSpools())
        showSpools();
    else if (m_page == Page::Spool && m_spoolShown == spoolState())
        return; // nothing of it changed
    else if (isSpoolmanPage() || m_page == Page::Settings || m_page == Page::Start)
        m_stale = true;
}

// ---- Spools

// Picked while the list was loading
void Ui::takeRest()
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    if (!m_filament.spoolId || view.server != m_spoolServer)
        return;
    const auto spool = std::find_if(view.spools.begin(), view.spools.end(),
                                    [this](const osc::spoolman::Spool &s) { return s.id == m_filament.spoolId; });
    if (spool == view.spools.end() || spool->remainingWeight == m_filament.remaining)
        return;
    m_filament.remaining = spool->remainingWeight;
    m_stale = m_stale || (m_page == Page::Form && !m_process);
}

void Ui::openSpools()
{
    m_text.clear();
    m_searching = false;
    m_spoolsTop = 0;
    m_wantsReason = false;
    loadSpools();
    open(Page::Spools);
}

void Ui::backToSpools()
{
    m_text = m_spoolSearch;
    m_searching = false;
    m_wantsReason = false;
    const SpoolmanView &view = m_hooks.spoolman->view();
    const bool loading = view.state == State::Working && view.action == Job::List;
    // Another action may have stopped the loading
    if (!view.listed || view.state == State::Failed || (m_hooks.spoolman->awaitsList() && !loading))
        loadSpools();
    open(Page::Spools);
}

bool Ui::showsSpools() const
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    return view.listed && view.state != State::Ask
        && (view.state != State::Failed || view.action == Job::Find || (isUnreachable(view) && !m_wantsReason));
}

void Ui::loadSpools()
{
    Spoolman &spoolman = *m_hooks.spoolman;
    if (spoolman.view().server.empty()) // card inserted meanwhile?
        spoolman.begin();
    if (!spoolman.view().server.empty())
        spoolman.reload();
}

void Ui::spoolsScreen()
{
    Spoolman &spoolman = *m_hooks.spoolman;
    const SpoolmanView &view = spoolman.view();
    if (view.state == State::Ask)
        return questionScreen(view.question, [this](bool yes) { m_hooks.spoolman->answer(yes); });
    const Action back = [this] {
        m_hooks.spoolman->cancel();
        open(Page::Start);
    };
    if (showsSpools()) {
        const auto pick = [this](int found) {
            Spoolman &s = *m_hooks.spoolman;
            if (m_spoolmanRevision != s.revision())
                return; // another list since the tap
            if (found == ArchivedRow) {
                m_wantsReason = true;
                return s.load(!s.view().archived);
            }
            m_spool = s.view().spools[static_cast<size_t>(found)];
            m_spoolSearch = m_text;
            m_spoolsTop = m_list->scrollY();
            open(Page::Spool);
        };
        searchList("Spoolman", " ", back, [this](int index, List::Row *r) { spoolRow(index, r); }, pick);
        if (m_searching)
            return;
        m_refresh = box(m_screen, 264, 28, 56, 56, color::Background);
        lv_obj_center(label(m_refresh, 0, 0, 0, LV_SYMBOL_REFRESH, Size::Large, color::Text));
        tapped(m_refresh, [this] {
            m_wantsReason = true;
            loadSpools();
        });
        return showSpoolsState();
    }
    statusBar();
    header("Spoolman", back);
    const std::string &server = view.server;
    if (view.state != State::Failed) {
        emblem(120, Tone::Neutral, LV_SYMBOL_DOWNLOAD, render(OSC_TR("OsdUi", "Loading spools ...")));
        return;
    }
    const bool offline = view.code == "offline";
    emblem(88, Tone::Warning, LV_SYMBOL_WARNING,
           isUnreachable(view) ? render(OSC_TR("OsdUi", "No connection")) : render(OSC_TR("OsdUi", "Not done")));
    lv_obj_t *area = scrollArea(m_screen, 12, 232, 304, 168);
    label(area, 4, 0, 288, render(view.message) + (server.empty() ? "" : "\n\n" + server), Size::Small, color::Text);
    if (offline)
        actionButton(0, 2, render(OSC_TR("OsdUi", "Wi-Fi")), color::Raised, [this] { openWifi(); });
    else
        actionButton(0, 2, render(OSC_TR("OsdUi", "Settings")), color::Raised,
                     [this] { openSpoolmanSettings(Page::Start); });
    actionButton(1, 2, render(OSC_TR("OsdUi", "Try again")), color::Primary, [this] {
        // As asked before, e.g. with archived spools
        m_hooks.spoolman->view().server.empty() ? loadSpools() : m_hooks.spoolman->retry();
    });
}

// Another list, tag or owner
void Ui::showSpools()
{
    showSpoolsState();
    search(true);
}

void Ui::showSpoolsState()
{
    if (!m_subtitle)
        return; // searching
    const SpoolmanView &view = m_hooks.spoolman->view();
    const bool list = view.action == Job::List, loading = list && view.state == State::Working;
    const bool old = list && view.state == State::Failed;
    lv_label_set_text(m_subtitle, (loading ? render(OSC_TR("OsdUi", "Loading spools ..."))
                                   : old   ? render(OSC_TR("OsdUi", "No connection"))
                                           : tagLine()).c_str());
    lv_obj_set_style_text_color(m_subtitle, lv_color_hex(old ? color::Warning : color::Muted), 0);
    lv_obj_set_hidden(m_refresh, loading);
}

void Ui::spoolRow(int index, List::Row *r) const
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    const int found = m_found[static_cast<size_t>(index)];
    if (found == ArchivedRow) {
        r->name = render(OSC_TR("OsdUi", "Archived spools, too"));
        r->selected = view.archived;
        return;
    }
    const osc::spoolman::Spool &s = view.spools[static_cast<size_t>(found)];
    r->name = s.vendor.empty() || s.material.empty() ? s.vendor + s.material : s.vendor + ' ' + s.material;
    // A long color name is cut last
    r->detail = "#" + std::to_string(s.id);
    append(&r->detail, s.archived ? render(OSC_TR("OsdUi", "archived")) : std::string());
    append(&r->detail, s.remainingWeight ? grams(*s.remainingWeight) : std::string());
    append(&r->detail, s.filament);
    r->dot = true;
    r->colorHex = s.firstColor();
    r->selected = view.spool && view.spool->id == s.id;
}

std::string Ui::tagOwner() const
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    if (view.uid.empty())
        return render(OSC_TR("OsdUi", "no tag"));
    if (view.spool)
        return render(spoolText(view.spool->id));
    if (view.filament)
        return render(OSC_TR("OsdUi", "filament %1").arg("#" + std::to_string(view.filament->id)));
    if (view.ownerKnown)
        return render(OSC_TR("OsdUi", "not linked"));
    return view.state == State::Working ? render(OSC_TR("OsdUi", "is being checked ..."))
                                        : render(OSC_TR("OsdUi", "not checked"));
}

std::string Ui::tagLine() const
{
    return m_hooks.spoolman->view().uid.empty() ? tagOwner() : "Tag: " + tagOwner();
}

// ---- One spool

// What its page shows and offers
std::string Ui::spoolState() const
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    const auto found = std::find_if(view.spools.begin(), view.spools.end(),
                                    [this](const osc::spoolman::Spool &s) { return s.id == m_spool.id; });
    const osc::spoolman::Spool &s = found == view.spools.end() ? m_spool : *found;
    std::string out;
    const auto add = [&out](const std::string &part) { out += part + '\n'; };
    const auto number = [&add](const std::optional<double> &n) { add(n ? osc::numberText(*n) : std::string()); };
    add(view.state == State::Ask ? view.question.id : std::string());
    add(view.uid);
    add(tagOwner());
    add(view.action == Job::Find && view.state == State::Failed ? render(view.message) : std::string());
    for (const std::string &text : {s.vendor, s.material, s.filament, s.colorHex})
        add(text);
    for (const double n : {s.fullWeight, s.values.diameter, s.values.density, s.values.extruderTemp * 1.0,
                           s.values.bedTemp * 1.0, s.archived * 1.0, s.tags.size() * 1.0})
        number(n);
    number(s.remainingWeight);
    number(s.values.emptySpool);
    return out;
}

void Ui::spoolScreen()
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    m_spoolShown = spoolState();
    if (view.state == State::Ask)
        return questionScreen(view.question, [this](bool yes) { m_hooks.spoolman->answer(yes); });
    for (const osc::spoolman::Spool &s : view.spools) {
        if (s.id == m_spool.id)
            m_spool = s;
    }
    const osc::spoolman::Spool &s = m_spool;
    const bool here = view.spool && view.spool->id == s.id;
    statusBar();
    header("#" + std::to_string(s.id),
           [this] { backToSpools(); }, s.vendor);
    lv_obj_t *dot = circle(m_screen, 268, 36, 40, parseColor(s.firstColor(), color::Surface));
    outline(dot, 2, color::Line);
    lv_obj_t *area = scrollArea(m_screen, 12, 92, 304, 240);
    int y = 0;
    fact(area, &y, render(OSC_TR("OsdUi", "Tag on the reader")),
         here ? render(OSC_TR("OsdUi", "linked to this spool")) : tagOwner(), here ? color::GoodLight : color::Text);
    if (view.action == Job::Find && view.state == State::Failed && !view.uid.empty())
        fact(area, &y, render(OSC_TR("OsdUi", "Details")), render(view.message), color::Warning);
    fact(area, &y, "Status", s.archived ? render(OSC_TR("OsdUi", "archived")) : "", color::Text);
    std::string product = s.material;
    append(&product, s.filament);
    fact(area, &y, "Filament", product, color::Text);
    fact(area, &y, render(OSC_TR("OsdUi", "Remaining")), s.remainingWeight ? grams(*s.remainingWeight) : "", color::Text);
    std::string colors = s.colorHex.empty() ? "" : "#" + s.colorHex;
    for (std::size_t at = colors.find(','); at != std::string::npos; at = colors.find(',', at + 1))
        colors.insert(at + 1, " #");
    fact(area, &y, render(OSC_TR("OsdUi", "Color code")), colors, color::Text);
    fact(area, &y, render(OSC_TR("OsdUi", "Nozzle temperature")), temperatures(s.values.extruderTemp, s.values.extruderTemp),
         color::Text);
    fact(area, &y, "Tags", s.tags.empty() ? "" : std::to_string(s.tags.size()), color::Text);

    // Without a tag the mode that is on
    const bool openPrintTag = view.uid.empty() ? !isOffered(mode::OpenSpool) && m_session.view().nfcV
                                               : isType5Uid(view.uid);
    if (isOffered(openPrintTag ? mode::OpenPrintTag : mode::OpenSpool))
        tapped(button(m_screen, 12, 340, 296, 56,
                      render(modeTitle(openPrintTag ? mode::OpenPrintTag : mode::OpenSpool)),
                      color::Raised),
               [this, openPrintTag] { fillForm(m_spool, openPrintTag ? Format::OpenPrintTag : Format::OpenSpool); });
    if (view.uid.empty())
        return centered(m_screen, 430, render(OSC_TR("OsdUi", "Place a tag to link it.")), Size::Small, color::Muted), void();
    if (here)
        actionButton(0, 1, render(OSC_TR("OsdUi", "Unlink tag")), color::Raised, [this] {
            m_hooks.spoolman->unlink();
            open(Page::SpoolmanResult);
        });
    else
        actionButton(0, 1, render(OSC_TR("OsdUi", "Link tag")), color::Primary, [this] {
            m_hooks.spoolman->link(m_spool.id);
            open(Page::SpoolmanResult);
        });
}

// Always shown before it is written
void Ui::fillForm(const osc::spoolman::Spool &spool, Format format)
{
    withList(DataKind::OpenSpool, osc::trimmed(spool.vendor), format == Format::OpenPrintTag ? "OpenPrintTag" : "OpenSpool", Page::Spool,
             [this, spool, format] {
                 m_filament.pickSpool(table(DataKind::OpenSpool), spool);
                 m_spoolServer = m_hooks.spoolman->view().server;
                 takeRest();
                 m_product.reset();
                 dataChanged();
                 openForm(format, Page::Spool);
             });
}

// ---- Result of an action

void Ui::spoolmanResultScreen()
{
    Spoolman &spoolman = *m_hooks.spoolman;
    const SpoolmanView &view = spoolman.view();
    const bool check = view.action == Job::Check;
    if (view.askKey)
        return questionScreen(withPasswordHint(keyQuestion()), [this](bool yes) { m_hooks.spoolman->answerKey(yes); });
    if (view.state == State::Ask)
        return questionScreen(view.question, [this](bool yes) { m_hooks.spoolman->answer(yes); });
    if (view.state == State::Idle) { // not moved
        if (spoolman.awaitsList())
            spoolman.reload(); // stopped by the action
        m_page = Page::Spool;
        return spoolScreen();
    }
    const bool done = view.state == State::Done, working = view.state == State::Working;
    statusBar();
    emblem(64, done ? Tone::Good : working ? Tone::Neutral : Tone::Warning,
           done ? LV_SYMBOL_OK : working ? LV_SYMBOL_UPLOAD : LV_SYMBOL_WARNING,
           done            ? render(OSC_TR("OsdUi", "Done"))
           : !working      ? render(OSC_TR("OsdUi", "Not done"))
           : check         ? render(OSC_TR("OsdUi", "Connecting ..."))
                           : render(OSC_TR("OsdUi", "Saving in Spoolman ...")));
    std::string text = working ? std::string() : render(view.message);
    const bool unsaved = done && check && !view.stored;
    if (unsaved)
        text += '\n' + render(view.secret == Secrets::State::NoKey
            ? OSC_TR("OsdUi", "The server is not saved; it is needed again after the next start.")
            : view.secret == Secrets::State::Newer
            ? Secrets::notSavedNewer()
            : Secrets::text(view.secret));
    lv_obj_t *area = scrollArea(m_screen, 12, 212, 304, 188);
    lv_obj_set_style_text_align(label(area, 4, 0, 288, text, Size::Small, color::Text), LV_TEXT_ALIGN_CENTER, 0);
    // A link under way cannot be stopped
    if (working && !check)
        return;
    const Action back = [this, check] {
        m_hooks.spoolman->cancel();
        check ? open(Page::SpoolmanSettings) : backToSpools();
    };
    if (working)
        return void(actionButton(0, 1, render(OSC_TR("OsdUi", "Cancel")), color::Raised, back));
    if (!done) {
        // The same address is refused again
        const bool refused = view.code == SP_ERR_INVALID_ARGUMENT;
        actionButton(0, refused ? 1 : 2, render(OSC_TR("OsdUi", "Back")), color::Raised, back);
        if (!refused)
            actionButton(1, 2, render(OSC_TR("OsdUi", "Try again")), color::Primary,
                         [this, check] { check ? connectSpoolman() : m_hooks.spoolman->retry(); });
        return;
    }
    actionButton(0, unsaved ? 2 : 1, "OK", unsaved ? color::Raised : color::Primary, [this, check] {
        osc::wipe(&m_password);
        if (!check)
            backToSpools();
        else if (m_setupFrom == Page::Start)
            openSpools();
        else
            leaveSpoolmanSettings(m_setupFrom);
    });
    if (unsaved)
        actionButton(1, 2, render(OSC_TR("OsdUi", "Save")), color::Primary, [this] { m_hooks.spoolman->store(); });
}

// ---- Settings

void Ui::openSpoolmanSettings(Page from)
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    if (view.server.empty() && view.stored) // card inserted meanwhile?
        m_hooks.spoolman->begin();
    m_setupFrom = from;
    m_server = view.server;
    m_user = view.user;
    osc::wipe(&m_password);
    m_keepPassword = view.hasPassword;
    m_cardReady = m_hooks.spoolman->card() == Storage::State::Ready;
    open(Page::SpoolmanSettings);
}

void Ui::leaveSpoolmanSettings(Page to)
{
    osc::wipe(&m_password);
    osc::wipe(&m_text);
    m_hooks.spoolman->cancel(); // failed: back to the stored one
    open(to);
}

// Never for another server or user
bool Ui::keepsPassword() const
{
    return m_keepPassword && m_hooks.spoolman->keepsPassword(m_server, m_user);
}

// http:// is the usual case
std::string Ui::shownServer(const std::string &server)
{
    return server.rfind("http://", 0) == 0 ? server.substr(7) : server;
}

void Ui::spoolmanSettingsScreen()
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    const std::string none = render(OSC_TR("OpenSpoolTab", "not set"));
    statusBar();
    header("Spoolman", [this] { leaveSpoolmanSettings(m_setupFrom); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 176);
    row(list, 0, 56, render(OSC_TR("OsdUi", "Address")), m_server.empty() ? none : shownServer(m_server), true,
        [this] {
            openInput(Page::SpoolmanServer, m_server.empty() ? "http://" : m_server, Keys::Layout::Letters);
        });
    row(list, 56, 56, render(OSC_TR("OsdUi", "User name")), m_user.empty() ? none : m_user, true,
        [this] { openInput(Page::SpoolmanUser, m_user, Keys::Layout::Letters); });
    if (!m_user.empty())
        row(list, 112, 56, render(OSC_TR("OsdUi", "Password")), m_password.empty() && !keepsPassword() ? none : "••••••",
            true, [this] {
                m_visible = false;
                osc::wipe(&m_text);
                m_text.reserve(Spoolman::MaxPassword + 1); // no copies while it grows
                openInput(Page::SpoolmanPassword, std::move(m_text), Keys::Layout::Letters);
            });
    const osc::Text hint = view.server.empty() && !view.message.isEmpty() ? view.message
        : m_cardReady ? osc::Text()
                      : OSC_TR("OsdUi", "No usable microSD card: the server is kept only until the next start.");
    label(m_screen, 16, 276, 288, render(hint), Size::Small, color::Warning);
    if (view.stored || m_hooks.spoolman->hasRecord()) {
        lv_obj_t *forget = button(m_screen, 12, 340, 296, 56, render(OSC_TR("OsdUi", "Forget server")), color::Raised);
        tapped(forget, [this] { open(Page::SpoolmanForget); });
    }
    if (!m_server.empty())
        actionButton(0, 1, render(OSC_TR("OsdUi", "Connect")), color::Primary, [this] { connectSpoolman(); });
}

void Ui::connectSpoolman()
{
    std::optional<std::string> password;
    if (!keepsPassword())
        password = m_password;
    m_hooks.spoolman->setUp(m_server, m_user, password);
    if (password)
        osc::wipe(&*password);
    open(Page::SpoolmanResult);
}

void Ui::spoolmanForgetScreen()
{
    osc::Question q;
    q.title = OSC_TR("OsdUi", "Forget server?");
    q.text = OSC_TR("OsdUi", "Address and login are deleted from the device.");
    q.acceptText = OSC_TR("OsdUi", "Forget server");
    questionScreen(q, [this](bool yes) {
        if (!yes)
            return open(Page::SpoolmanSettings);
        m_hooks.spoolman->forget();
        openSpoolmanSettings(m_setupFrom);
    });
}

void Ui::spoolmanServerScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Address")), [this] { open(Page::SpoolmanSettings); });
    field(92, 296, "http://", {});
    //: keep the example address
    label(m_screen, 16, 150, 288, render(OSC_TR("OsdUi", "With http:// or https:// and port, e.g. http://spoolman.local:7912")),
          Size::Small, color::Muted);
    keys(Spoolman::MaxServer, [this] { return osc::spoolman::parseServer(m_text, nullptr).isValid(); }, [this] {
        m_server = osc::spoolman::parseServer(m_text, nullptr).text();
        open(Page::SpoolmanSettings);
    });
}

void Ui::spoolmanUserScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "User name")), [this] { open(Page::SpoolmanSettings); });
    field(92, 296, render(OSC_TR("OpenSpoolTab", "not set")), {});
    label(m_screen, 16, 150, 288, render(OSC_TR("OsdUi", "Only if a proxy in front of Spoolman asks for a login.")),
          Size::Small, color::Muted);
    keys(Spoolman::MaxUser, [] { return true; }, [this] {
        m_user = osc::trimmed(m_text);
        if (m_user.empty())
            osc::wipe(&m_password);
        open(Page::SpoolmanSettings);
    });
}

void Ui::spoolmanPasswordScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Password")), [this] {
        osc::wipe(&m_text);
        open(Page::SpoolmanSettings);
    }, m_user);
    passwordField(92);
    keys(Spoolman::MaxPassword, [] { return true; }, [this] {
        m_password.reserve(Spoolman::MaxPassword + 1);
        m_password = m_text;
        osc::wipe(&m_text);
        m_keepPassword = false;
        open(Page::SpoolmanSettings);
    });
}

// ---- Server from the PC

void Ui::serverTransferScreen()
{
    osc::Question q = withPasswordHint(keyQuestion());
    if (m_hooks.transfer->asks() == Transfer::Asks::Save) {
        const Transfer::Server &server = m_hooks.transfer->server();
        q = {};
        q.title = OSC_TR("OsdUi", "Spoolman from the PC");
        q.text = osc::Text("", "%1\n\n%2\n\n%3")
                     .arg(OSC_TR("OsdUi", "Save this Spoolman server on the device?"))
                     .arg(server.address + (server.user.empty() ? "" : '\n' + server.user))
                     .arg(pcHint());
        q.acceptText = OSC_TR("OsdUi", "Save");
    }
    questionScreen(q, [this](bool yes) {
        const unsigned before = m_hooks.spoolman->revision();
        const bool check = m_hooks.spoolman->view().action == Job::Check;
        m_hooks.transfer->answer(yes);
        if (m_hooks.spoolman->revision() == before) // nothing saved
            return;
        m_formFrom = Page::Start; // maybe a spool of the old server
        const bool setup = m_page == Page::SpoolmanSettings || m_page == Page::SpoolmanServer
            || m_page == Page::SpoolmanUser || m_page == Page::SpoolmanPassword || m_page == Page::SpoolmanForget
            || (m_page == Page::SpoolmanResult && check);
        if (setup)
            leaveSpoolmanSettings(m_setupFrom);
        // Spools of the old server are gone
        if (setup ? m_setupFrom == Page::Start : isSpoolmanPage())
            openSpools();
    });
}

} // namespace osd::ui
