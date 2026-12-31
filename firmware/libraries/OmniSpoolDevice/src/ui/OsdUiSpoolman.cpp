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
using osc::spoolman::Choice;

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
    return std::to_string(static_cast<long>(weight + 0.5));
}

// others: all rows; full: with its maker
List::Row rowOf(const Choice &choice, const std::vector<Choice> &others, bool full)
{
    const osc::spoolman::Filament &f = choice.filament;
    const auto any = [&others](auto is) { return std::any_of(others.begin(), others.end(), is); };
    List::Row row;
    if (choice.kind == Choice::Kind::Spool) {
        const bool mixed = full || any([&f](const Choice &c) {
            return c.kind == Choice::Kind::Filament && c.filament.id != f.id;
        });
        const bool tagged = choice.spool.isTagged();
        //: %1 = "#17"
        const osc::Text name = tagged ? OSC_TR("OsdUi", "Spool %1") : OSC_TR("OsdUi", "Spool %1 without a tag");
        row.name = render(osc::Text(name).arg("#" + std::to_string(choice.spool.id)));
        std::string link = render(OSC_TR("OsdUi", "only link"));
        if (tagged)
            //: the spool gets this one, too
            link = render(OSC_TR("OsdUi", "second tag"));
        if (choice.spool.remainingWeight)
            row.detail = render(OSC_TR("OsdUi", "%1 g left").arg(grams(*choice.spool.remainingWeight))) + ", ";
        row.detail += tagged || !mixed ? link : osc::spoolman::choiceName(choice, full);
        return row;
    }
    row.name = osc::spoolman::choiceName(choice, full);
    // Else only their material differs
    if (any([&](const Choice &c) {
            return c.kind != Choice::Kind::Spool && c.filament.material != f.material
                && osc::spoolman::choiceName(c, false) == row.name;
        }))
        row.name = osc::spoolman::choiceName(choice, true);
    if (row.name.empty())
        row.name = render(OSC_TR("OsdUi", "filament %1").arg("#" + std::to_string(f.id)));
    row.good = choice.kind == Choice::Kind::Filament;
    if (row.good)
        //: a filament that is there already
        row.detail = render(OSC_TR("OsdUi", "in Spoolman"));
    else
        //: a filament that is not there yet
        row.detail = render(OSC_TR("OsdUi", "create new"));
    return row;
}

} // namespace

bool Ui::isSpoolmanPage() const
{
    return m_page == Page::Spools || m_page == Page::Spool || m_page == Page::SpoolmanResult
        || m_page == Page::SpoolmanSettings || isNewSpoolPage(m_page);
}

bool Ui::isPageOfSpool() const
{
    return m_page == Page::Spool || m_page == Page::WriteSpool || m_page == Page::Weigh || m_page == Page::EmptySpool
        || m_page == Page::Locations || m_page == Page::Location;
}

void Ui::spoolmanChanged()
{
    m_spoolmanRevision = m_hooks.spoolman->revision();
    if (m_link == Link::Started)
        m_stale = true;
    if (m_process || asksTransfer())
        return;
    if (m_page == Page::Spools && m_list && showsSpools())
        showSpools();
    else if (m_page == Page::Locations && m_list)
        showLocations();
    else if (m_page == Page::Spool && m_spoolShown == spoolState())
        return; // nothing of it changed
    else if (m_page == Page::Start)
        m_stale = m_stale || (isOffered(mode::Spoolman) && m_spoolShown != spoolmanTile().text);
    else if (m_page == Page::Tag)
        m_stale = m_stale || m_newSpoolShown != offersNewSpool();
    else if (m_page == Page::NewSpool && m_hooks.spoolman->view().state == State::Working
             && m_shown[2] == static_cast<int>(State::Working))
        return; // only the next request
    else if (isSpoolmanPage() || m_page == Page::Settings)
        m_stale = true;
}

// Names the spool of the tag
Ui::Tile Ui::spoolmanTile()
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    Tile tile{LV_SYMBOL_LIST, render(modeTitle(mode::Spoolman)), "Spoolman", {}, TileStatus::Neutral,
              [this] { openSpools(); }};
    if (!view.stored && view.server.empty()) {
        tile.text = render(OSC_TR("OsdUi", "not set up"));
        tile.action = [this] { openSpoolmanSettings(Page::Start); };
        return tile;
    }
    const Card *card = shownCard();
    if (!card || !view.ownerKnown || view.uid != osc::spoolman::normalizeUid(card->uid))
        return tile;
    if (!view.spool) {
        tile.text = tagOwner();
        return tile;
    }
    const osc::spoolman::Spool &s = *view.spool;
    tile.text = "#" + std::to_string(s.id);
    append(&tile.text, s.archived ? render(OSC_TR("OsdUi", "archived"))
                       : s.remainingWeight ? grams(*s.remainingWeight) + " g" : std::string());
    tile.status = s.archived ? TileStatus::Neutral : TileStatus::Good;
    tile.action = [this, spool = s] { openSpool(spool); };
    return tile;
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

void Ui::takeSpool(const osc::spoolman::Spool &spool)
{
    m_spool = spool;
    m_pickedFrom = m_hooks.spoolman->view().server;
    m_spoolSearch.clear();
    m_spoolsTop = 0;
    m_withoutTag = false;
}

void Ui::openSpool(const osc::spoolman::Spool &spool)
{
    takeSpool(spool);
    loadSpools();
    open(Page::Spool);
}

void Ui::openSpools()
{
    m_text.clear();
    m_searching = false;
    m_spoolsTop = 0;
    m_withoutTag = false;
    m_wantsReason = false;
    m_hooks.spoolman->checkOwner();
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
            if (found == NothingRow)
                return;
            if (found == ArchivedRow) {
                m_wantsReason = true;
                return s.load(!s.view().archived);
            }
            m_spool = s.view().spools[static_cast<size_t>(found)];
            m_pickedFrom = s.view().server;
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
        spoolButtons();
        return showSpoolsState();
    }
    statusBar();
    header("Spoolman", back);
    if (view.state != State::Failed) {
        emblem(120, Tone::Neutral, LV_SYMBOL_DOWNLOAD, render(OSC_TR("OsdUi", "Loading spools ...")));
        return;
    }
    spoolmanFailure(Page::Start, [this] {
        // As asked before, e.g. with archived spools
        m_hooks.spoolman->view().server.empty() ? loadSpools() : m_hooks.spoolman->retry();
    });
}

// Below a header
void Ui::spoolmanFailure(Page from, Action again)
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    const std::string &server = view.server;
    const bool offline = view.code == "offline";
    emblem(88, Tone::Warning, LV_SYMBOL_WARNING,
           isUnreachable(view) ? render(OSC_TR("OsdUi", "No connection")) : render(OSC_TR("OsdUi", "Not done")));
    lv_obj_t *area = scrollArea(m_screen, 12, 232, 304, 168);
    label(area, 4, 0, 288, render(view.message) + (server.empty() ? "" : "\n\n" + server), Size::Small, color::Text);
    if (offline)
        actionButton(0, 2, render(OSC_TR("OsdUi", "Wi-Fi")), color::Raised, [this] { openWifi(); });
    else
        actionButton(0, 2, render(OSC_TR("OsdUi", "Settings")), color::Raised,
                     [this, from] { openSpoolmanSettings(from); });
    actionButton(1, 2, render(OSC_TR("OsdUi", "Try again")), color::Primary, std::move(again));
}

void Ui::spoolButtons()
{
    lv_obj_t *order = box(m_screen, 12, 146, 176, 44, color::Raised, 10);
    const std::string shown = render(osc::spoolman::orderText(m_hooks.spoolman->order()));
    lv_obj_align(line(order, 0, 0, 134, shown, Size::Small, color::Text), LV_ALIGN_LEFT_MID, 14, 0);
    lv_obj_align(label(order, 0, 0, 0, LV_SYMBOL_DOWN, Size::Small, color::Muted), LV_ALIGN_RIGHT_MID, -12, 0);
    tapped(order, [this] {
        m_spoolSearch = m_text;
        m_spoolsTop = m_list->scrollY();
        open(Page::SpoolOrder);
    });
    lv_obj_t *filter = box(m_screen, 196, 146, 112, 44, m_withoutTag ? color::Primary : color::Raised, 10);
    //: spools without one, short
    lv_obj_center(label(filter, 0, 0, 0, render(OSC_TR("OsdUi", "Without tag")), Size::Small, color::Text));
    tapped(filter, [this] {
        m_withoutTag = !m_withoutTag;
        m_stale = true;
    });
}

void Ui::spoolOrderScreen()
{
    statusBar();
    //: of the spools in the list
    header(render(OSC_TR("OsdUi", "Order")), [this] { backToSpools(); });
    lv_obj_t *list = scrollArea(m_screen, 12, 84, 304, 392);
    int index = 0;
    for (const osc::spoolman::Order o : osc::spoolman::Orders) {
        choice(list, index++, render(osc::spoolman::orderText(o)), o == m_hooks.spoolman->order(), [this, order = o] {
            m_hooks.spoolman->sortBy(order);
            m_hooks.setSpoolOrder(order);
            m_spoolsTop = 0;
            backToSpools();
        });
    }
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
    if (found == NothingRow) {
        r->name = render(osc::spoolman::nothingText(view.spools.size(), m_withoutTag, !m_text.empty()));
        return;
    }
    const osc::spoolman::Spool &s = view.spools[static_cast<size_t>(found)];
    r->name = "#" + std::to_string(s.id);
    append(&r->name, s.vendor.empty() || s.material.empty() ? s.vendor + s.material : s.vendor + ' ' + s.material);
    // Cut from the end
    if (m_hooks.spoolman->order() == osc::spoolman::Order::LastUsed)
        r->detail = s.lastUsed.substr(0, 10);
    append(&r->detail, s.archived ? render(OSC_TR("OsdUi", "archived")) : std::string());
    append(&r->detail, s.remainingWeight ? grams(*s.remainingWeight) + " g" : std::string());
    append(&r->detail, s.filament);
    append(&r->detail, s.location);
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
    for (const Format format : spoolFormats())
        add(formatName(format));
    if (m_page == Page::WriteSpool)
        return out; // nothing else on it
    const auto number = [&add](const std::optional<double> &n) { add(n ? osc::numberText(*n) : std::string()); };
    add(view.state == State::Ask ? view.question.id : std::string());
    add(view.uid);
    add(tagOwner());
    add(view.action == Job::Find && view.state == State::Failed ? render(view.message) : std::string());
    for (const std::string &text : {s.vendor, s.material, s.filament, s.colorHex, s.location})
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
    takeNewest();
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
    const std::string left = !s.remainingWeight ? std::string()
        : s.fullWeight > 0 ? weight(grams(s.fullWeight), grams(*s.remainingWeight)) : grams(*s.remainingWeight) + " g";
    fact(area, &y, render(OSC_TR("OsdUi", "Remaining")), left, color::Text);
    //: where the spool is kept
    fact(area, &y, render(OSC_TR("OsdUi", "Location")),
         s.location.empty() ? render(OSC_TR("OsdUi", "none")) : s.location, color::Text, [this] { openLocations(); });
    std::string colors = s.colorHex.empty() ? "" : "#" + s.colorHex;
    for (std::size_t at = colors.find(','); at != std::string::npos; at = colors.find(',', at + 1))
        colors.insert(at + 1, " #");
    fact(area, &y, render(OSC_TR("OsdUi", "Color code")), colors, color::Text);
    fact(area, &y, render(OSC_TR("OsdUi", "Nozzle temperature")), temperatures(s.values.extruderTemp, s.values.extruderTemp),
         color::Text);
    fact(area, &y, "Tags", s.tags.empty() ? "" : std::to_string(s.tags.size()), color::Text);

    // Off: nothing to do it with
    const auto add = [this](int column, int buttonY, const osc::Text &text, std::uint32_t background, bool on, Action action) {
        lv_obj_t *b = button(m_screen, 12 + column * 154, buttonY, 142, 56, render(text), on ? background : color::Surface);
        if (on)
            tapped(b, std::move(action));
        else
            lv_obj_set_style_text_color(lv_obj_get_child(b, 0), lv_color_hex(color::Disabled), 0);
    };
    //: short: writes a tag for this spool
    add(0, 340, OSC_TR("OsdUi", "Write"), color::Primary, !spoolFormats().empty(), [this] { writeSpool(); });
    add(1, 340, here ? OSC_TR("OsdUi", "Unlink") : OSC_TR("OsdUi", "Link"), color::Raised, !view.uid.empty(), [this, here] {
        here ? m_hooks.spoolman->unlink() : m_hooks.spoolman->link(m_spool.id);
        open(Page::SpoolmanResult);
    });
    add(0, 412, OSC_TR("OsdUi", "Weigh"), color::Raised, true, [this] { openWeigh(); });
    add(1, 412, OSC_TR("OsdUi", "Spool empty"), color::Raised, !s.archived, [this] {
        m_hooks.spoolman->retire(m_spool);
        open(Page::SpoolmanResult);
    });
}

void Ui::backToSpool()
{
    // Changed, or stopped by the action
    if (!m_hooks.spoolman->view().listed || m_hooks.spoolman->awaitsList())
        m_hooks.spoolman->reload();
    m_hooks.spoolman->checkOwner();
    open(Page::Spool);
}

// ---- Write a tag for the spool

std::vector<Ui::Format> Ui::spoolFormats() const
{
    const std::string &uid = m_hooks.spoolman->view().uid;
    const View &view = m_session.view();
    return offeredFormats(!isType5Uid(uid), uid.empty() ? view.nfcV : isType5Uid(uid),
                          view.tag != View::Tag::Present || view.card.fitsTigerTag);
}

void Ui::writeSpool()
{
    const std::vector<Format> formats = spoolFormats();
    if (formats.size() == 1)
        fillForm(m_spool, formats.front());
    else if (!formats.empty())
        open(Page::WriteSpool);
}

static std::string subtitleOf(const osc::spoolman::Spool &spool)
{
    std::string text = "#" + std::to_string(spool.id);
    append(&text, spool.filament.empty() ? spool.material : spool.filament);
    return text;
}

void Ui::writeSpoolScreen()
{
    m_spoolShown = spoolState();
    statusBar();
    header(render(OSC_TR("OsdUi", "Write")), [this] { open(Page::Spool); }, subtitleOf(m_spool));
    formatList(spoolFormats(), [this](Format format) { fillForm(m_spool, format); });
}

int Ui::linksTo() const
{
    // Another server has other spools
    const bool same = m_hooks.spoolman && m_hooks.spoolman->view().server == m_spoolServer;
    return same ? m_formSpool : 0;
}

void Ui::linkLine()
{
    if (!linksTo())
        return;
    spoolSymbol(m_screen, 16, 387, color::PrimaryLight);
    //: a tag that is still to be written; %1 = "spool #17"
    line(m_screen, 38, 384, 270, render(OSC_TR("OsdUi", "Will be linked to %1").arg(spoolText(linksTo()))), Size::Small,
         color::PrimaryLight);
}

// The tag may be off the reader already
void Ui::linkWritten()
{
    const View &view = m_session.view();
    if (m_link == Link::Wanted && view.state == View::State::Done) {
        m_link = linksTo() ? Link::Started : Link::None;
        if (m_link == Link::None)
            return;
        m_protection = osc::TagProtection::None; // the form is left without its arrow
        m_hooks.spoolman->setTag(view.card.uid);
        m_hooks.spoolman->link(linksTo());
        m_stale = true;
    }
    if (view.state != View::State::None || m_link == Link::None)
        return;
    // Left, maybe by the next tag
    if (std::exchange(m_link, Link::None) == Link::Wanted)
        return;
    const State state = m_hooks.spoolman->view().state;
    state == State::Done || state == State::Idle ? backToSpool() : open(Page::SpoolmanResult);
}

// Written, then linked: one result
void Ui::linkScreen()
{
    const View &written = m_session.view();
    const SpoolmanView &view = m_hooks.spoolman->view();
    if (view.state == State::Ask)
        return questionScreen(view.question, [this](bool yes) { m_hooks.spoolman->answer(yes); });
    const bool working = view.state == State::Working, failed = view.state == State::Failed;
    const bool warning = failed || !written.caution.isEmpty();
    statusBar();
    emblem(64, working ? Tone::Neutral : warning ? Tone::Warning : Tone::Good,
           working ? LV_SYMBOL_UPLOAD : warning ? LV_SYMBOL_WARNING : LV_SYMBOL_OK,
           render(working  ? OSC_TR("OsdUi", "Saving in Spoolman ...")
                  : failed ? OSC_TR("OsdUi", "Not linked")
                           : OSC_TR("OsdUi", "Done")));
    lv_obj_t *area = scrollArea(m_screen, 12, 212, 304, 188);
    int y = 0;
    const auto add = [area, &y](const std::string &text, std::uint32_t text_color) {
        if (text.empty())
            return;
        lv_obj_t *l = label(area, 4, y, 288, text, Size::Small, text_color);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_update_layout(l);
        y += lv_obj_get_height(l) + 6;
    };
    add(render(written.caution), color::Warning);
    //: %1 = "OpenSpool"
    add(render(OSC_TR("OsdUi", "%1 written and verified.").arg(formatName(m_format))), color::Text);
    add(render(written.message), color::Text);
    if (working)
        return;
    const osc::Text spool = spoolText(m_formSpool);
    add(render(failed                      ? view.message
               : view.state == State::Done ? OSC_TR("OsdUi", "Tag linked to %1.").arg(spool)
                                           : OSC_TR("OsdUi", "Tag not linked to %1.").arg(spool)), color::Text);
    const Action back = [this] {
        m_link = Link::None;
        m_session.leave(m_hooks.now());
        backToSpool();
    };
    if (!failed)
        return void(actionButton(0, 1, "OK", color::Primary, back));
    actionButton(0, 2, render(OSC_TR("OsdUi", "Back")), color::Raised, back);
    actionButton(1, 2, render(OSC_TR("OsdUi", "Try again")), color::Primary, [this] { m_hooks.spoolman->retry(); });
}

// ---- Link another tag of the spool

// Not after a reset; archived ones are empty
const osc::spoolman::Spool *Ui::spoolOfSpared() const
{
    const std::string &uid = m_session.spared();
    if (!m_hooks.spoolman || uid.empty() || !m_session.view().repeats || !m_taken.usable())
        return nullptr;
    const SpoolmanView &view = m_hooks.spoolman->view();
    const bool known = view.spool && !view.spool->archived && view.uid == osc::spoolman::normalizeUid(uid);
    return known ? &*view.spool : nullptr;
}

// The tag may be off the reader already
void Ui::linkTo(const osc::spoolman::Spool &spool, const std::string &uid)
{
    takeSpool(spool);
    m_protection = osc::TagProtection::None; // the form is left without its arrow
    m_session.leave(m_hooks.now());
    m_hooks.spoolman->setTag(uid);
    m_hooks.spoolman->link(spool.id);
    open(Page::SpoolmanResult);
}

// ---- Weigh it

void Ui::openWeigh()
{
    m_scale.clear();
    m_emptySpool = m_spool.values.emptySpool;
    openInput(m_emptySpool ? Page::Weigh : Page::EmptySpool, {}, Keys::Layout::Number);
}

void Ui::weighScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Weigh")), [this] { open(Page::Spool); }, subtitleOf(m_spool));
    field(88, 296, render(OSC_TR("OsdUi", "Grams")), {});
    m_unit = label(lv_obj_get_parent(m_field), 0, 11, 0, "g", Size::Medium, color::Text);
    line(m_screen, 16, 138, 288, render(OSC_TR("OsdUi", "Spool with its filament on the scale")), Size::Small, color::Muted);
    m_net = line(m_screen, 16, 159, 288, "", Size::Medium, color::Text);
    lv_obj_t *list = box(m_screen, 12, 186, 296, 48, color::Background);
    row(list, 0, 48, render(OSC_TR("OsdUi", "Empty spool")), grams(*m_emptySpool) + " g", true, [this] {
        m_scale = m_text;
        openInput(Page::EmptySpool, {}, Keys::Layout::Number);
    });
    updateField();
    showNet();
    keys(5, [this] {
        return !m_text.empty() && osc::spoolman::weighProblem(m_spool, osc::toInt(m_text), *m_emptySpool).isEmpty();
    }, [this] {
        m_hooks.spoolman->weigh(m_spool, osc::toInt(m_text), *m_emptySpool);
        open(Page::SpoolmanResult);
    });
}

void Ui::showNet()
{
    const std::optional<double> &before = m_spool.remainingWeight;
    const int scale = osc::toInt(m_text);
    const osc::Text problem = osc::spoolman::weighProblem(m_spool, scale, *m_emptySpool);
    std::string text;
    std::uint32_t text_color = color::GoodLight;
    if (m_text.empty()) {
        text_color = color::Muted;
        if (before)
            text = render(OSC_TR("OsdUi", "Remaining so far: %1 g").arg(grams(*before)));
    } else if (!problem.isEmpty()) {
        text_color = color::Warning;
        text = render(problem);
    } else {
        const std::string left = grams(osc::spoolman::netWeight(scale, *m_emptySpool));
        text = render(before ? OSC_TR("OsdUi", "Remaining: %1 g, before %2 g").arg(left).arg(grams(*before))
                             : OSC_TR("OsdUi", "Remaining: %1 g").arg(left));
    }
    lv_label_set_text(m_net, text.c_str());
    lv_obj_set_style_text_color(m_net, lv_color_hex(text_color), 0);
}

void Ui::emptySpoolScreen()
{
    const auto weigh = [this] { openInput(Page::Weigh, m_scale, Keys::Layout::Number); };
    statusBar();
    header(render(OSC_TR("OsdUi", "Empty spool")), [this, weigh] { m_emptySpool ? weigh() : open(Page::Spool); },
           subtitleOf(m_spool));
    field(88, 296, render(OSC_TR("OsdUi", "Grams")), {});
    m_unit = label(lv_obj_get_parent(m_field), 0, 11, 0, "g", Size::Medium, color::Text);
    updateField();
    line(m_screen, 16, 138, 288, render(OSC_TR("OsdUi", "Spool without filament on the scale")), Size::Small, color::Muted);
    keys(4, [this] { return !m_text.empty(); }, [this, weigh] {
        m_emptySpool = osc::toInt(m_text);
        weigh();
    });
}

// ---- Where it is kept

void Ui::openLocations()
{
    m_hooks.spoolman->places();
    open(Page::Locations);
}

void Ui::locationsScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Location")), [this] { open(Page::Spool); }, subtitleOf(m_spool));
    const auto fill = [this](int index, List::Row *r) {
        if (index == static_cast<int>(m_locations.size())) {
            r->name = render(OSC_TR("OsdUi", "Other location ..."));
            return;
        }
        const std::string &location = m_locations[static_cast<size_t>(index)];
        r->name = location.empty() ? render(OSC_TR("OsdUi", "none")) : location;
        r->selected = location == m_spool.location;
    };
    m_list = std::make_unique<List>(m_screen, 92, 388, fill, [this](int index) {
        if (index == static_cast<int>(m_locations.size()))
            m_pending = [this] { openInput(Page::Location, {}, Keys::Layout::Letters); };
        else
            m_pending = [this, location = m_locations[static_cast<size_t>(index)]] { setLocation(location); };
    });
    showLocations();
}

// The list may have come after the tap
void Ui::takeNewest()
{
    for (const osc::spoolman::Spool &s : m_hooks.spoolman->view().spools) {
        if (s.id == m_spool.id)
            m_spool = s;
    }
}

// Known at once; Spoolman's own come later
void Ui::showLocations()
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    takeNewest();
    m_locations = osc::spoolman::knownLocations(view.locations, view.spools);
    m_locations.insert(m_locations.begin(), std::string());
    // An archived spool is not in the list
    if (std::find(m_locations.begin(), m_locations.end(), m_spool.location) == m_locations.end())
        m_locations.push_back(m_spool.location);
    m_list->setCount(static_cast<int>(m_locations.size()) + 1, m_list->scrollY());
}

void Ui::locationScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Location")), [this] { open(Page::Locations); }, subtitleOf(m_spool));
    field(92, 296, render(OSC_TR("OsdUi", "Name")), {});
    keys(osc::spoolman::MaxLocation, [this] { return !osc::trimmed(m_text).empty(); }, [this] {
        setLocation(osc::trimmed(m_text));
    });
}

void Ui::setLocation(const std::string &location)
{
    if (location == m_spool.location)
        return open(Page::Spool);
    m_hooks.spoolman->relocate(m_spool, location);
    open(Page::SpoolmanResult);
}

// Always shown before it is written
void Ui::fillForm(const osc::spoolman::Spool &spool, Format format)
{
    withList(DataKind::OpenSpool, osc::trimmed(spool.vendor), formatName(format), Page::Spool,
             [this, spool, format, server = m_pickedFrom] {
                 m_protection = osc::TagProtection::None; // never by accident
                 m_filament.pickSpool(table(DataKind::OpenSpool), spool);
                 m_spoolServer = server;
                 takeRest();
                 m_product.reset();
                 dataChanged();
                 openForm(format, Page::Spool);
                 m_formSpool = spool.id;
             });
}

// ---- New spool for a read tag

bool Ui::isNewSpoolPage(Page page)
{
    return page == Page::NewSpool || page == Page::NewSpoolFilament || page == Page::OtherFilaments
        || page == Page::OtherFilament || page == Page::NewSpoolWeight;
}

bool Ui::offersNewSpool() const
{
    const Card *card = shownCard();
    if (!card || !card->values.usable() || !m_hooks.spoolman || !isOffered(mode::Spoolman))
        return false;
    const SpoolmanView &view = m_hooks.spoolman->view();
    const bool owned = (view.spool || view.filament) && view.uid == osc::spoolman::normalizeUid(card->uid);
    return (view.stored || !view.server.empty()) && !owned;
}

// Maybe gone since the tap
bool Ui::hasOffer() const
{
    return !m_hooks.spoolman->view().offer.uid.empty();
}

// The next tag changes nothing
void Ui::openNewSpool(const std::string &uid, const osc::filamenttag::TagValues &values)
{
    m_choice.reset();
    m_newWeight.reset();
    m_hooks.spoolman->offer(uid, values);
    m_pickedFrom = m_hooks.spoolman->view().server;
    open(Page::NewSpool);
}

void Ui::newSpoolScreen()
{
    const SpoolmanView &view = m_hooks.spoolman->view();
    if (view.state == State::Ask)
        return questionScreen(view.question, [this](bool yes) { m_hooks.spoolman->answer(yes); });
    const Action leave = [this] {
        m_hooks.spoolman->cancel();
        open(Page::Tag);
    };
    statusBar();
    header(render(OSC_TR("OsdUi", "New spool")), leave);
    if (view.state == State::Working) {
        emblem(120, Tone::Neutral, LV_SYMBOL_DOWNLOAD, render(OSC_TR("OsdUi", "Looking in Spoolman ...")));
        return void(actionButton(0, 1, render(OSC_TR("OsdUi", "Cancel")), color::Raised, leave));
    }
    if (view.state == State::Failed)
        return spoolmanFailure(Page::Tag, [this] {
            m_hooks.spoolman->retry();
            m_pickedFrom = m_hooks.spoolman->view().server; // card inserted meanwhile
        });
    if (!view.spool && !view.filament)
        return newSpoolForm(leave);
    //: the tag has a spool or filament there
    emblem(88, Tone::Neutral, LV_SYMBOL_OK, render(OSC_TR("OsdUi", "Already in Spoolman")));
    lv_obj_t *area = scrollArea(m_screen, 12, 232, 304, 168);
    lv_obj_set_style_text_align(label(area, 4, 0, 288, render(view.message), Size::Small, color::Text),
                                LV_TEXT_ALIGN_CENTER, 0);
    if (view.spool)
        actionButton(0, 1, "OK", color::Primary, [this, spool = *view.spool] { openSpool(spool); });
    else
        actionButton(0, 1, render(OSC_TR("OsdUi", "Back")), color::Raised, leave);
}

// Always shown before anything is saved
void Ui::newSpoolForm(Action leave)
{
    const osc::spoolman::Offer &offer = m_hooks.spoolman->view().offer;
    if (!m_choice && offer.chosen >= 0) {
        m_choiceRow = offer.chosen;
        m_choice = offer.choices[static_cast<size_t>(m_choiceRow)];
    }
    std::string product = offer.tag.product();
    append(&product, offer.tag.color);
    filamentCard(offer.tag.hex, offer.tag.brand, product, {});
    const bool any = !offer.choices.empty() || !offer.filaments.empty();
    if (any) {
        List::Row shown;
        if (m_choice)
            shown = rowOf(*m_choice, offer.choices, m_choiceRow < 0);
        else
            shown.name = render(OSC_TR("OsdUi", "Choose filament"));
        lv_obj_t *r = box(m_screen, 12, 180, 296, 86, color::Background);
        label(r, 12, 8, 0, "Filament in Spoolman", Size::Small, color::Muted);
        line(r, 12, 29, 250, shown.name, Size::Medium, color::Text);
        line(r, 12, 57, 250, shown.detail, Size::Small, shown.good ? color::GoodLight : color::Muted);
        label(r, 272, 30, 0, LV_SYMBOL_RIGHT, Size::Medium, color::Muted);
        box(m_screen, 12, 266, 296, 1, color::Line);
        tapped(r, [this] {
            m_hooks.spoolman->view().offer.choices.empty() ? openOtherFilaments() : open(Page::NewSpoolFilament);
        });
    }
    const bool links = m_choice && m_choice->kind == Choice::Kind::Spool; // has its weight
    if (m_choice && !links) {
        const double full = newSpoolWeight();
        const std::string size = full > 0 ? grams(full) : std::string();
        const std::optional<int> left = osc::filamenttag::gramsLeft(size, offer.tag.remaining);
        lv_obj_t *list = box(m_screen, 12, 267, 296, 52, color::Background);
        row(list, 0, 52, render(OSC_TR("OsdUi", "Weight")),
            size.empty() ? render(OSC_TR("OpenSpoolTab", "not set"))
                         : weight(size, left ? std::to_string(*left) : std::string()),
            true, [this] { openInput(Page::NewSpoolWeight, {}, Keys::Layout::Number); });
    }
    if (!m_choice) {
        const int top = any ? 276 : 184;
        lv_obj_t *area = scrollArea(m_screen, 12, top, 304, 404 - top);
        label(area, 4, 0, 288, render(offer.problem), Size::Small, color::Warning);
    }
    actionButton(0, any ? 2 : 1, render(OSC_TR("OsdUi", "Cancel")), color::Raised, std::move(leave));
    if (!any)
        return;
    std::string text = render(OSC_TR("OsdUi", "Link"));
    if (!links)
        //: button: a new spool in Spoolman
        text = render(OSC_TR("OsdUi", "Create"));
    if (m_choice)
        return void(actionButton(1, 2, text, color::Primary, [this] {
            if (!hasOffer())
                return;
            m_hooks.spoolman->create(*m_choice, newSpoolWeight());
            open(Page::SpoolmanResult);
        }));
    lv_obj_t *off = button(m_screen, 166, 412, 142, 56, text, color::Surface);
    lv_obj_set_style_text_color(lv_obj_get_child(off, 0), lv_color_hex(color::Disabled), 0);
}

double Ui::newSpoolWeight() const
{
    return m_newWeight ? *m_newWeight : osc::spoolman::startWeight(m_hooks.spoolman->view().offer, *m_choice);
}

// isOffer: any other filament is the last row
void Ui::choiceList(const std::vector<Choice> &choices, bool isOffer, Action back)
{
    statusBar();
    header("Filament", std::move(back));
    const int count = static_cast<int>(choices.size());
    const bool others = isOffer && !m_hooks.spoolman->view().offer.filaments.empty();
    const auto fill = [this, all = &choices, count, isOffer](int index, List::Row *r) {
        if (index == count) {
            r->name = render(OSC_TR("OsdUi", "Other filament ..."));
            r->detail = render(OSC_TR("OsdUi", "search in Spoolman"));
            r->selected = m_choice && m_choiceRow < 0;
            return;
        }
        const Choice &choice = (*all)[static_cast<size_t>(index)];
        *r = rowOf(choice, *all, !isOffer && choice.kind != Choice::Kind::Spool);
        r->selected = isOffer && m_choice && m_choiceRow == index;
    };
    m_list = std::make_unique<List>(m_screen, 92, 388, fill, [this, all = &choices, count, isOffer](int index) {
        if (index == count)
            m_pending = [this] { openOtherFilaments(); };
        else
            m_pending = [this, all, isOffer, index] {
                if (hasOffer())
                    pickChoice((*all)[static_cast<size_t>(index)], isOffer ? index : -1);
            };
    });
    m_list->setCount(count + (others ? 1 : 0), 0);
}

void Ui::pickChoice(const Choice &choice, int row)
{
    m_choice = choice;
    m_choiceRow = row;
    open(Page::NewSpool);
}

void Ui::openOtherFilaments()
{
    m_text.clear();
    m_searching = false;
    open(Page::OtherFilaments);
}

void Ui::otherFilamentsScreen()
{
    const auto back = [this] {
        open(m_hooks.spoolman->view().offer.choices.empty() ? Page::NewSpool : Page::NewSpoolFilament);
    };
    const auto fill = [this](int index, List::Row *r) {
        const int found = m_found[static_cast<size_t>(index)];
        if (found == NothingRow) {
            r->name = render(OSC_TR("OsdUi", "No filament found"));
            return;
        }
        const osc::spoolman::Spool f = osc::spoolman::spoolOf(m_hooks.spoolman->view().offer.filaments[static_cast<size_t>(found)]);
        r->name = "#" + std::to_string(f.filamentId);
        append(&r->name, f.vendor.empty() || f.material.empty() ? f.vendor + f.material : f.vendor + ' ' + f.material);
        r->detail = f.fullWeight > 0 ? grams(f.fullWeight) + " g" : std::string();
        append(&r->detail, f.filament);
        r->dot = true;
        r->colorHex = f.firstColor();
        r->selected = m_choice && m_choiceRow < 0 && m_choice->filament.id == f.filamentId;
    };
    searchList("Filament", {}, back, fill, [this](int found) {
        if (found == NothingRow || !hasOffer())
            return;
        const osc::spoolman::Offer &offer = m_hooks.spoolman->view().offer;
        const osc::spoolman::Filament &f = offer.filaments[static_cast<size_t>(found)];
        m_otherChoices.clear();
        // Offered already: the same rows, with its spools
        for (const Choice &choice : offer.choices) {
            if (choice.kind != Choice::Kind::New && choice.filament.id == f.id)
                m_otherChoices.push_back(choice);
        }
        if (m_otherChoices.empty())
            m_otherChoices = osc::spoolman::choicesOf(offer, f);
        m_otherChoices.size() == 1 ? pickChoice(m_otherChoices.front(), -1) : open(Page::OtherFilament);
    });
}

void Ui::newSpoolWeightScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Weight")), [this] { open(Page::NewSpool); });
    field(92, 296, render(OSC_TR("OsdUi", "Grams without the spool")), {});
    keys(5, [this] {
        const int weight = osc::toInt(m_text);
        return weight >= osc::spoolman::MinWeight && weight <= osc::spoolman::MaxWeight;
    }, [this] {
        m_newWeight = osc::toInt(m_text);
        open(Page::NewSpool);
    });
}

void Ui::leaveNewSpool()
{
    m_hooks.spoolman->cancel();
    const osc::spoolman::Spool spool = m_hooks.spoolman->saved();
    spool.id > 0 ? openSpool(spool) : open(Page::Tag);
}

// ---- Result of an action

void Ui::spoolmanResultScreen()
{
    Spoolman &spoolman = *m_hooks.spoolman;
    const SpoolmanView &view = spoolman.view();
    const bool check = view.action == Job::Check, create = view.action == Job::Create;
    if (view.askKey)
        return questionScreen(withPasswordHint(keyQuestion()), [this](bool yes) { m_hooks.spoolman->answerKey(yes); });
    if (view.state == State::Ask)
        return questionScreen(view.question, [this](bool yes) { m_hooks.spoolman->answer(yes); });
    if (view.state == State::Idle && create) { // not moved, nothing saved
        m_page = Page::NewSpool;
        return newSpoolScreen();
    }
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
    const bool kept = view.action == Job::Weigh || view.action == Job::Relocate; // still in the list
    const Action back = [this, check, create, kept] {
        if (create)
            return leaveNewSpool();
        m_hooks.spoolman->cancel();
        check ? open(Page::SpoolmanSettings) : kept ? backToSpool() : backToSpools();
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
    actionButton(0, unsaved ? 2 : 1, "OK", unsaved ? color::Raised : color::Primary, [this, check, create, kept] {
        if (create)
            return leaveNewSpool();
        osc::wipe(&m_password);
        if (kept)
            m_spool = m_hooks.spoolman->saved();
        if (!check)
            kept ? backToSpool() : backToSpools();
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
        // Spools and the offer are gone
        if (m_databasesFrom == Page::Spools || m_databasesFrom == Page::SpoolmanResult
            || isNewSpoolPage(m_databasesFrom))
            m_databasesFrom = Page::Start;
        if (setup ? m_setupFrom == Page::Start : isPageOfSpool() || isSpoolmanPage() || m_page == Page::SpoolOrder)
            openSpools();
    });
}

} // namespace osd::ui
