#include "OsdUi.h"

#include "OsdFormat.h"
#include "OsdWidgets.h"

#include <bitset>
#include <iterator>
#include <utility>

namespace osd::ui {

namespace {

using texts::render;
using Content = osc::taganalysis::Content;

constexpr std::uint32_t Timeouts[] = {30, 60, 180, 300, 600, 1800, 0}; // user decision 2026-12-19

std::string timeoutText(std::uint32_t seconds)
{
    if (seconds == 0)
        return render(OSC_TR("OsdUi", "Never"));
    if (seconds < 60)
        return render(OSC_TR("OsdUi", "%1 s").arg(seconds));
    return render(OSC_TR("OsdUi", "%1 min").arg(seconds / 60));
}

std::string brightnessText(int level)
{
    return std::to_string(level * 100 / MaxBrightness) + " %";
}

std::string filamentLine(const Card &card)
{
    std::string text = temperatures(card.minTemp, card.maxTemp);
    // Short line: what is left counts more
    if (card.left.empty() && !card.diameter.empty())
        append(&text, decimal(card.diameter) + " mm");
    append(&text, weight(card.weight, card.left));
    return text;
}

std::string contentTitle(Content content)
{
    switch (content) {
    case Content::Unknown:
        break;
    case Content::Empty:
        return render(OSC_TR("OsdUi", "Empty tag"));
    case Content::OpenSpool:
        return "OpenSpool";
    case Content::Ndef:
        return render(OSC_TR("OsdUi", "Other NDEF data"));
    case Content::Bambu:
        return "Bambu Lab";
    case Content::Partial:
        return render(OSC_TR("OsdUi", "Partly erased tag"));
    case Content::OpenPrintTag:
        return "OpenPrintTag";
    case Content::TigerTag:
        return "TigerTag";
    }
    return render(OSC_TR("OsdUi", "Unknown content"));
}

} // namespace

Ui::Ui(Session &session, Settings settings, Hooks hooks)
    : m_session(session), m_settings(std::move(settings)), m_hooks(std::move(hooks))
{
}

void Ui::create(lv_obj_t *screen)
{
    m_screen = screen;
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, lv_color_hex(color::Background), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    rebuild();
}

void Ui::open(Page page)
{
    m_page = page;
    m_stale = true;
}

void Ui::update()
{
    if (m_pending) {
        const Action action = std::move(m_pending);
        m_pending = nullptr;
        // The PC asked after the tap
        const bool outdated = m_hooks.transfer && m_transferRevision != m_hooks.transfer->revision();
        if (!outdated && !tooEarly())
            action();
    }
    linkWritten();
    // Starting, PcBusy: as before
    if (const View::Tag tag = m_session.view().tag; tag != View::Tag::Starting && tag != View::Tag::PcBusy)
        m_readerKnown = tag != View::Tag::NoReader;
    if (!m_stale && m_hooks.wifi && m_wifiRevision != m_hooks.wifi->revision())
        wifiChanged();
    if (m_hooks.spoolman) {
        const bool idle = m_session.view().state == View::State::None;
        if (idle && (m_page == Page::Spools || m_page == Page::Spool || m_page == Page::WriteSpool)) {
            m_hooks.spoolman->setTag(m_session.view().uid);
        } else if (idle && m_page == Page::Start && isOffered(mode::Spoolman)) {
            const Card *card = shownCard();
            m_hooks.spoolman->lookAt(card ? card->uid : std::string());
        }
        if (m_spoolmanRevision != m_hooks.spoolman->revision()) {
            takeRest();
            if (!m_stale)
                spoolmanChanged();
        }
    }
    if (m_page == Page::PasswordWork && !m_process && m_filesRevision != m_hooks.passwordFiles->revision())
        m_stale = true;
    if (m_hooks.transfer && m_transferRevision != m_hooks.transfer->revision())
        m_stale = true;
    if (m_page == Page::Firmware && m_updateRevision != m_hooks.update->revision())
        m_stale = true;
    if (!m_nextKinds.empty())
        loadNext();
    if (m_page == Page::Databases && m_databasesRevision != m_hooks.databases->revision())
        m_stale = true;
    // Once: it goes on without the page, too
    const bool pc = m_hooks.databases && m_hooks.databases->view().state == DataView::State::FromPc;
    if (std::exchange(m_pcShown, pc) != pc && pc && !m_setup && m_page != Page::Databases)
        openDatabases(m_page == Page::AskLoad ? Page::Settings : m_page); // that answers it
    // The PC took the reader: nothing runs here
    if (m_page != Page::Firmware && m_hooks.update->view().state == UpdateView::State::FromPc)
        open(Page::Firmware);
    if (m_stale || (m_revision != m_session.revision() && !stays())) {
        rebuild();
        return;
    }
    if (m_revision != m_session.revision()) {
        m_revision = m_session.revision();
        if ((m_page == Page::SetupTags || m_page == Page::Databases) && m_possible != possibleModes())
            return rebuild(); // the reader is known now
        if ((m_page == Page::Spool || m_page == Page::WriteSpool) && m_spoolShown != spoolState())
            return rebuild(); // another kind of tag
        fillStatusBar();
        updateFit();
    }
    if (m_loadBar)
        m_page == Page::Databases ? showDatabaseLoaded() : showLoaded();
    if (m_changed)
        inputChanged();
    const bool isDrawn = m_hooks.now() - m_shownAt >= DrawnMs;
    if (m_loading && m_page == Page::TigerProducts && isDrawn)
        loadTigerProducts();
    else if (m_loading && m_page == Page::CloneMaterials && isDrawn)
        loadCollection();
    else if (m_page == Page::Reading && isDrawn)
        readList();
    else if (m_page == Page::SetupCard && m_cardStep == CardStep::Format && isDrawn)
        formatCard();
    else if (m_rowWanted >= 0)
        loadRow();
    if (m_stepRevision != m_session.stepRevision())
        updateStep();
}

bool Ui::stays() const
{
    return !m_process && m_session.view().state == View::State::None
        && (asksTransfer() || (m_page != Page::Start && m_page != Page::Tag));
}

bool Ui::placedInTheDark()
{
    if (m_setup || m_session.view().state != View::State::None || asksTransfer() || !givesWay(m_page))
        return false;
    if (m_page == Page::Databases)
        leaveDatabases(); // forgets its message
    open(Page::Start);
    return true;
}

// Unlisted pages stay
bool Ui::givesWay(Page page) const
{
    switch (page) {
    case Page::Settings:
    case Page::Brightness:
    case Page::Timeout:
    case Page::Language:
    case Page::Sounds:
    case Page::Sound:
    case Page::Volume:
    case Page::Wifi:
    case Page::TagPasswords:
    case Page::TagPassword:
    case Page::PasswordFiles:
        return true;
    case Page::Modes:
        return kindsOf(m_addedModes).empty(); // else leaveModes() may ask
    case Page::WifiNetwork:
        return m_hooks.wifi->view().state == WifiView::State::Connected && m_hooks.wifi->view().stored;
    case Page::SpoolmanSettings: {
        const SpoolmanView &view = m_hooks.spoolman->view();
        return m_server == view.server && m_user == view.user && m_password.empty()
            && m_keepPassword == view.hasPassword;
    }
    case Page::Databases:
        return m_hooks.databases->view().failed.empty()
            && (m_databasesFrom == Page::Start || givesWay(m_databasesFrom));
    case Page::Firmware:
        return m_settings.firmwareNote == FirmwareNote::Worked
            && m_hooks.update->view().state == UpdateView::State::Idle;
    default:
        return false;
    }
}

void Ui::rebuild()
{
    // Another server has another spool of this number
    if ((isPageOfSpool() || isNewSpoolPage(m_page)) && m_hooks.spoolman->view().server != m_pickedFrom)
        openSpools();
    m_stale = false;
    m_revision = m_session.revision();
    m_wifiRevision = m_hooks.wifi ? m_hooks.wifi->revision() : 0;
    m_spoolmanRevision = m_hooks.spoolman ? m_hooks.spoolman->revision() : 0;
    m_filesRevision = m_hooks.passwordFiles ? m_hooks.passwordFiles->revision() : 0;
    m_transferRevision = m_hooks.transfer ? m_hooks.transfer->revision() : 0;
    m_updateRevision = m_hooks.update->revision();
    m_possible = possibleModes();
    m_databasesRevision = m_hooks.databases ? m_hooks.databases->revision() : 0;
    m_loadBar = m_loadText = m_loadLeft = nullptr;
    m_bar = m_status = m_subtitle = m_fit = m_count = m_field = m_cursor = m_swatch = m_refresh = nullptr;
    m_unit = m_net = nullptr;
    m_changed = false;
    if (m_form)
        m_formY = lv_obj_get_scroll_y(m_form);
    m_form = nullptr;
    lv_obj_clean(m_screen);
    m_list.reset(); // after its objects
    m_rowWanted = -1;
    m_keys.reset();
    m_actions.clear();
    m_pending = nullptr; // its object is gone
    const View::State state = m_session.view().state;
    m_process = state != View::State::None;
    // The tag a page was about is gone
    if (m_page == Page::Tag && (m_process || !shownCard()))
        m_page = Page::Start;
    if (asksTransfer())
        transferScreen(); // the page below keeps its input
    else if (state == View::State::Ask)
        questionScreen(m_session.view().question, [this](bool yes) { m_session.answer(yes, m_hooks.now()); });
    else if (m_process)
        processScreen();
    else
        pageScreen();
    updateStep();
    if (const auto shown = shownNow(); shown != m_shown) {
        m_shown = shown;
        m_shownAt = m_hooks.now();
    }
}

std::array<int, 4> Ui::shownNow() const
{
    std::array<int, 4> shown = {static_cast<int>(m_page), static_cast<int>(m_session.view().state), 0, 0};
    if (asksTransfer())
        return {-1, static_cast<int>(m_hooks.transfer->asks()), 0, 0};
    // A question after a question: new screen
    if (m_session.view().state == View::State::Ask) {
        shown[2] = static_cast<int>(m_session.view().shown);
        return shown;
    }
    if (m_link == Link::Started) {
        shown[2] = static_cast<int>(m_hooks.spoolman->view().state);
        return shown;
    }
    if (m_page == Page::WifiNetwork && m_hooks.wifi) {
        const WifiView &view = m_hooks.wifi->view();
        shown[2] = static_cast<int>(view.state);
        shown[3] = view.askKey;
    } else if (isSpoolmanPage()) {
        const SpoolmanView &view = m_hooks.spoolman->view();
        shown[2] = static_cast<int>(view.state);
        shown[3] = view.askKey;
    } else if (m_page == Page::Tag) {
        shown[2] = m_newSpoolShown; // moves the others
    } else if (m_page == Page::CloneMaterials) {
        shown[2] = m_loading;
        shown[3] = m_dumpsError.isEmpty();
    } else if (m_page == Page::CloneSource) {
        shown[2] = m_source.error.isEmpty();
    } else if (m_page == Page::PasswordWork) {
        shown[2] = static_cast<int>(m_hooks.passwordFiles->view().state);
    } else if (m_page == Page::PasswordChoice || m_page == Page::PasswordCreate) {
        shown[2] = static_cast<int>(m_passwordsState);
    } else if (m_page == Page::Firmware) {
        shown[2] = static_cast<int>(m_hooks.update->view().state);
    } else if (m_page == Page::Databases) {
        shown[2] = static_cast<int>(m_hooks.databases->view().state);
    } else if (m_page == Page::TigerProducts) {
        shown[2] = m_loading;
    } else if (m_page == Page::SetupCard) {
        shown[2] = static_cast<int>(m_cardStep);
    }
    return shown;
}

void Ui::pageScreen()
{
    switch (m_page) {
    case Page::Start:
        return startScreen();
    case Page::Tag:
        return tagScreen();
    case Page::Settings:
        return settingsScreen();
    case Page::Brightness:
        return brightnessScreen();
    case Page::Timeout:
        return timeoutScreen();
    case Page::Language:
        return languageScreen();
    case Page::Form:
        return formScreen();
    case Page::Makers:
        return makersScreen();
    case Page::Materials:
        return materialsScreen();
    case Page::Colors:
        return colorsScreen();
    case Page::OwnMaker:
        return ownMakerScreen();
    case Page::Types:
        return typesScreen();
    case Page::Palette:
        return paletteScreen();
    case Page::Hex:
        return hexScreen();
    case Page::ColorName:
        return colorNameScreen();
    case Page::Temperature:
        return temperatureScreen();
    case Page::Weight:
        return weightScreen();
    case Page::OwnWeight:
        return ownWeightScreen();
    case Page::Diameter:
        return diameterScreen();
    case Page::Protection:
        return protectionScreen();
    case Page::Wifi:
        return wifiScreen();
    case Page::WifiName:
        return wifiNameScreen();
    case Page::WifiPassword:
        return wifiPasswordScreen();
    case Page::WifiNetwork:
        return wifiNetworkScreen();
    case Page::Spools:
        return spoolsScreen();
    case Page::Spool:
        return spoolScreen();
    case Page::WriteSpool:
        return writeSpoolScreen();
    case Page::Weigh:
        return weighScreen();
    case Page::EmptySpool:
        return emptySpoolScreen();
    case Page::SpoolOrder:
        return spoolOrderScreen();
    case Page::Locations:
        return locationsScreen();
    case Page::Location:
        return locationScreen();
    case Page::TagFormats:
        return tagFormatsScreen();
    case Page::NewSpool:
        return newSpoolScreen();
    case Page::NewSpoolFilament:
        return choiceList(m_hooks.spoolman->view().offer.choices, true, [this] { open(Page::NewSpool); });
    case Page::OtherFilaments:
        return otherFilamentsScreen();
    case Page::OtherFilament:
        return choiceList(m_otherChoices, false, [this] { open(Page::OtherFilaments); });
    case Page::NewSpoolWeight:
        return newSpoolWeightScreen();
    case Page::SpoolmanResult:
        return spoolmanResultScreen();
    case Page::SpoolmanSettings:
        return spoolmanSettingsScreen();
    case Page::SpoolmanServer:
        return spoolmanServerScreen();
    case Page::SpoolmanUser:
        return spoolmanUserScreen();
    case Page::SpoolmanPassword:
        return spoolmanPasswordScreen();
    case Page::SpoolmanForget:
        return spoolmanForgetScreen();
    case Page::Modes:
        return modesScreen();
    case Page::CloneMaterials:
        return cloneMaterialsScreen();
    case Page::CloneTypes:
        return cloneTypesScreen();
    case Page::CloneColors:
        return cloneColorsScreen();
    case Page::CloneScans:
        return cloneScansScreen();
    case Page::CloneSource:
        return cloneSourceScreen();
    case Page::TagPasswords:
        return tagPasswordsScreen();
    case Page::TagPassword:
        return tagPasswordScreen();
    case Page::TagPasswordDelete:
        return tagPasswordDeleteScreen();
    case Page::PasswordFiles:
        return passwordFilesScreen();
    case Page::PasswordImport:
        return passwordImportScreen();
    case Page::PasswordExport:
        return passwordExportScreen();
    case Page::PasswordRepeat:
        return passwordRepeatScreen();
    case Page::PasswordWork:
        return passwordWorkScreen();
    case Page::PasswordChoice:
        return passwordChoiceScreen();
    case Page::PasswordName:
        return passwordNameScreen();
    case Page::PasswordCreate:
        return passwordCreateScreen();
    case Page::Firmware:
        return firmwareScreen();
    case Page::Sounds:
        return soundsScreen();
    case Page::Sound:
        return soundScreen();
    case Page::Volume:
        return volumeScreen();
    case Page::TigerBrands:
        return tigerBrandsScreen();
    case Page::TigerProducts:
        return tigerProductsScreen();
    case Page::TigerMaterials:
        return tigerMaterialsScreen();
    case Page::TigerFinishes:
        return tigerFinishesScreen();
    case Page::Databases:
        return databasesScreen();
    case Page::Reading:
        return readingScreen();
    case Page::AskLoad:
        return askLoadScreen();
    case Page::SetupLanguage:
        return setupLanguageScreen();
    case Page::SetupCard:
        return setupCardScreen();
    case Page::SetupTags:
        return setupTagsScreen();
    }
}

void Ui::updateStep()
{
    m_stepRevision = m_session.stepRevision();
    const View &view = m_session.view();
    if (!m_bar)
        return;
    lv_obj_set_hidden(m_bar, view.total <= 0);
    if (view.total > 0) {
        lv_bar_set_range(m_bar, 0, view.total);
        lv_bar_set_value(m_bar, view.done, LV_ANIM_OFF);
    }
}

// ---- Parts

bool Ui::tooEarly() const
{
    return m_hooks.now() - m_shownAt < (asksTransfer() ? SuddenMs : GuardMs);
}

void Ui::tapped(lv_obj_t *object, Action action)
{
    // Not inside the event: it rebuilds the screen
    m_actions.push_back([this, action = std::move(action)] { m_pending = action; });
    onClick(
        object, [](lv_event_t *e) { (*static_cast<Action *>(lv_event_get_user_data(e)))(); }, &m_actions.back());
}

void Ui::statusBar()
{
    m_status = box(m_screen, 0, 0, 320, 28, color::Background);
    fillStatusBar();
}

void Ui::fillStatusBar()
{
    if (!m_status)
        return;
    lv_obj_clean(m_status);
    const View &view = m_session.view();
    std::string text;
    std::uint32_t dot = color::GoodLight;
    if (view.tag == View::Tag::Starting) {
        text = render(OSC_TR("OsdUi", "Looking for the reader"));
        dot = color::Disabled;
    } else if (view.tag == View::Tag::NoReader) {
        text = render(OSC_TR("OsdUi", "No reader"));
        dot = color::Warning;
    } else if (view.tag == View::Tag::PcBusy) {
        text = render(OSC_TR("OsdUi", "The PC is using the reader"));
        dot = color::PcLight;
    } else {
        text = render(OSC_TR("OsdUi", "Reader ready"));
    }
    circle(m_status, 12, 9, 10, dot);
    // The card of the start screen says it
    if (m_page != Page::Start || m_process || asksTransfer())
        line(m_status, 28, 4, 254, text, Size::Small, color::Muted);
    wifiSymbol();
}

void Ui::header(const std::string &title, Action back, const std::string &subtitle)
{
    lv_obj_t *t = line(m_screen, 60, subtitle.empty() ? 42 : 34, 200, title, Size::Large, color::Text);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    if (!subtitle.empty()) {
        m_subtitle = line(m_screen, 60, 64, 200, subtitle, Size::Small, color::Muted);
        lv_obj_set_style_text_align(m_subtitle, LV_TEXT_ALIGN_CENTER, 0);
    }
    if (!back)
        return;
    lv_obj_t *b = box(m_screen, 0, 28, 56, 56, color::Background);
    lv_obj_center(label(b, 0, 0, 0, LV_SYMBOL_LEFT, Size::Large, color::Text));
    tapped(b, std::move(back));
}

lv_obj_t *Ui::actionButton(int index, int count, const std::string &text, std::uint32_t background, Action action)
{
    const int width = count == 1 ? 296 : 142;
    lv_obj_t *b = button(m_screen, 12 + index * 154, 412, width, 56, text, background);
    tapped(b, std::move(action));
    return b;
}

void Ui::styleBar(lv_obj_t *bar, int y)
{
    lv_obj_remove_style_all(bar);
    lv_obj_set_pos(bar, 24, y);
    lv_obj_set_size(bar, 272, 8);
    for (const lv_part_t part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_radius(bar, 4, part);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, part);
    }
    lv_obj_set_style_bg_color(bar, lv_color_hex(color::Raised), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_color_hex(color::PrimaryLight), LV_PART_INDICATOR);
}

// Bar, filled by updateStep()
void Ui::progress(int y)
{
    m_bar = lv_bar_create(m_screen);
    styleBar(m_bar, y);
}

void Ui::row(lv_obj_t *list, int y, int height, const std::string &name, const std::string &value, bool more,
             Action action, const char *sign)
{
    const int text = (height - 26) / 2;
    lv_obj_t *r = box(list, 0, y, 296, height - 1, color::Background);
    lv_obj_t *n = label(r, 12, text, 0, name, Size::Medium, color::Muted);
    lv_obj_update_layout(n);
    // Name in full, value as it fits
    const int left = 12 + lv_obj_get_width(n) + 8, right = more ? 264 : 284;
    if (height >= 56 && textWidth(value, Size::Small) > right - left) {
        lv_obj_set_y(n, 3);
        line(r, 12, 30, right - 12, value, Size::Small, color::Text);
    } else {
        lv_obj_t *v = fitted(r, left, text, right - left, value, Size::Medium, Size::Small, color::Text);
        lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, 0);
    }
    if (more)
        label(r, 272, text, 0, sign, Size::Medium, color::Muted);
    box(list, 0, y + height - 1, 296, 1, color::Line);
    if (action)
        tapped(r, std::move(action));
}

void Ui::choice(lv_obj_t *list, int index, const std::string &name, bool selected, Action action)
{
    lv_obj_t *r = box(list, 0, index * 56, 296, 55, color::Background);
    line(r, 12, 15, 230, name, Size::Medium, color::Text);
    if (selected)
        label(r, 264, 15, 0, LV_SYMBOL_OK, Size::Medium, color::PrimaryLight);
    box(list, 0, index * 56 + 55, 296, 1, color::Line);
    tapped(r, std::move(action));
}

// ---- Start

void Ui::startScreen()
{
    statusBar();
    label(m_screen, 16, 38, 0, "OmniSpool", Size::Large, color::Text);
    lv_obj_t *gear = box(m_screen, 264, 28, 56, 56, color::Background);
    lv_obj_center(label(gear, 0, 0, 0, LV_SYMBOL_SETTINGS, Size::Large, color::Text));
    tapped(gear, [this] { open(Page::Settings); });
    tagCard();
    const View &view = m_session.view();
    const Card &card = view.card;
    const bool present = view.tag == View::Tag::Present;
    std::vector<Tile> tiles;
    if (isOffered(mode::OpenSpool))
        tiles.push_back(writeTile(modeTitle(mode::OpenSpool), "OpenSpool", Format::OpenSpool));
    if (isOffered(mode::Reset)) {
        tiles.push_back({LV_SYMBOL_REFRESH, render(modeTitle(mode::Reset)), render(OSC_TR("OsdUi", "Reset")), {},
                         present && card.canReset ? TileStatus::Neutral : TileStatus::Off, [this] {
                             const View &v = m_session.view();
                             // The card may be in by now
                             const bool tries = v.card.canReset || (m_hooks.passwords && v.card.needsPassword);
                             if (v.tag == View::Tag::Present && !tries)
                                 open(Page::Tag); // says why
                             else if (v.tag == View::Tag::Present)
                                 m_session.begin(resetMode(v.card.uid, m_hooks.passwords), m_hooks.now());
                         }});
    }
    if (view.nfcV && isOffered(mode::OpenPrintTag))
        tiles.push_back(writeTile(modeTitle(mode::OpenPrintTag), "OpenPrintTag", Format::OpenPrintTag));
    if (m_hooks.tiger && isOffered(mode::TigerTag))
        tiles.push_back(writeTile(modeTitle(mode::TigerTag), "TigerTag", Format::TigerTag));
    if (canClone())
        tiles.push_back({LV_SYMBOL_EDIT, render(modeTitle(mode::BambuClone)), "Bambu Lab", {}, TileStatus::Neutral,
                         [this] { openCollection(); }});
    if (m_hooks.spoolman && isOffered(mode::Spoolman)) {
        tiles.push_back(spoolmanTile());
        m_spoolShown = tiles.back().text;
    }
    showTiles(std::move(tiles));
}

const Card *Ui::shownCard() const
{
    const View &view = m_session.view();
    if (view.tag == View::Tag::Present)
        return &view.card;
    return view.tag == View::Tag::None && view.lifted && !view.last.uid.empty() ? &view.last : nullptr;
}

void Ui::tagCard()
{
    const View &view = m_session.view();
    lv_obj_t *c = box(m_screen, 12, 92, 296, 104, color::Surface, 12);
    const auto message = [&](const std::string &title, const std::string &text, std::uint32_t text_color) {
        lv_obj_t *t = line(c, 12, text.empty() ? 40 : 22, 272, title, Size::Medium, text_color);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_t *l = label(c, 12, 50, 272, text, Size::Small, color::Muted);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_height(l, 40);
    };
    switch (view.tag) {
    case View::Tag::Starting:
        message(render(OSC_TR("OsdUi", "Looking for the reader")), {}, color::Muted);
        return;
    case View::Tag::NoReader:
        message(render(OSC_TR("OsdUi", "No reader found")),
                render(OSC_TR("OsdUi", "Connect one or check its wiring.")), color::Warning);
        return;
    case View::Tag::PcBusy:
        outline(c, 2, color::Pc);
        message(render(OSC_TR("OsdUi", "The PC is using the reader")), {}, color::PcLight);
        return;
    case View::Tag::None:
        if (shownCard())
            break;
        message(render(OSC_TR("OsdUi", "Place a tag on the reader")), {}, color::Text);
        return;
    case View::Tag::Checking:
        message(render(OSC_TR("OsdUi", "Reading the tag")), {}, color::Text);
        lv_obj_set_y(lv_obj_get_child(c, 0), 26);
        progress(158);
        return;
    case View::Tag::Failed:
        outline(c, 2, color::Warning);
        message(render(OSC_TR("OsdUi", "The tag could not be read")), render(view.error), color::Warning);
        return;
    case View::Tag::Present:
        break;
    }
    const Card &card = *shownCard();
    const bool lifted = view.tag == View::Tag::None;
    tapped(c, [this] { open(Page::Tag); });
    if (lifted)
        outline(c, 1, color::Line);
    lv_obj_t *dot = circle(c, 12, 18, 56, parseColor(card.colorHex, color::Surface));
    outline(dot, 2, color::Line);
    if (card.colorHex.empty())
        lv_obj_center(label(dot, 0, 0, 0, card.content == Content::Empty ? "–" : "?", Size::Large, color::Muted));
    std::string big = card.material;
    append(&big, card.colorName);
    std::string small = filamentLine(card);
    if (big.empty()) {
        big = contentTitle(card.content);
        small = render(card.detail);
    }
    const int brand = !lifted ? 180 : card.warning.isEmpty() ? 160 : 138;
    line(c, 80, 8, brand, card.brand, Size::Medium, color::Muted);
    line(c, 80, 32, 206, big, Size::Large, color::Text);
    line(c, 80, 62, 206, small, Size::Small, color::Muted);
    label(c, 272, 78, 0, LV_SYMBOL_RIGHT, Size::Medium, color::Muted);
    if (!card.warning.isEmpty())
        label(c, lifted ? 222 : 266, 8, 0, LV_SYMBOL_WARNING, Size::Medium, color::Warning);
    if (!lifted)
        return void(line(c, 80, 82, 186, render(card.chip), Size::Small, color::Muted));
    noTagSymbol(c, 80, 83, color::Warning);
    line(c, 102, 82, 166, render(OSC_TR("OsdUi", "no longer on the reader")), Size::Small, color::Warning);
    lv_obj_t *clear = box(c, 252, 2, 40, 30, color::Surface, 8);
    lv_obj_center(label(clear, 0, 0, 0, LV_SYMBOL_CLOSE, Size::Medium, color::Text));
    lv_obj_set_ext_click_area(clear, 12);
    tapped(clear, [this] { m_session.forgetLast(); });
}

Ui::Tile Ui::writeTile(const osc::Text &title, const char *brief, Format format)
{
    // Known only with data to write
    std::string fit;
    TileStatus fits = TileStatus::Neutral;
    bool known = false;
    const bool chosen = !m_filament.data.brand.empty() || (format == Format::TigerTag && m_product);
    if (chosen && dataErrors(format).empty()) {
        const bool ok = tagReasons(format, &known).empty();
        if (known)
            fit = ok ? render(OSC_TR("OsdUi", "fits")) : render(OSC_TR("OsdUi", "does not fit"));
        if (known && ok)
            fits = TileStatus::Good;
    }
    return {LV_SYMBOL_EDIT, render(title), brief, fit, fits, [this, format] { openForm(format); }};
}

// Two columns; an odd last tile is wide
void Ui::showTiles(std::vector<Tile> tiles)
{
    const int count = static_cast<int>(tiles.size());
    if (count == 0) {
        // else the reader lacks them
        const bool off =
            !isOffered(mode::OpenPrintTag) && !(m_hooks.cloneBambu && m_hooks.dumps && isOffered(mode::BambuClone));
        if (off || m_session.view().tag >= View::Tag::None)
            centered(m_screen, 300, render(off ? OSC_TR("OsdUi", "All modes are turned off in the settings.")
                                               : OSC_TR("OsdUi", "This reader does not support the modes that are turned on.")),
                     Size::Small, color::Muted);
        return;
    }
    const int columns = count > 2 ? 2 : 1, rows = (count + columns - 1) / columns;
    const int top = rows > 2 ? 204 : 212, height = rows > 3 ? 60 : rows > 2 ? 84 : 116;
    const int step = height + (rows > 3 ? 7 : rows > 2 ? 8 : 12);
    for (int i = 0; i < count; ++i) {
        Tile &tile = tiles[static_cast<size_t>(i)];
        const bool wide = columns == 1 || (i % 2 == 0 && i == count - 1);
        lv_obj_t *t = box(m_screen, 12 + i % columns * 154, top + i / columns * step, wide ? 296 : 142, height,
                          color::Surface, 12);
        if (wide)
            wideTile(t, height, tile);
        else if (rows > 3)
            compactTile(t, height, tile);
        else if (rows > 2)
            smallTile(t, tile);
        else
            largeTile(t, tile);
        tapped(t, std::move(tile.action));
    }
}

namespace {

lv_obj_t *tileIcon(lv_obj_t *t, const char *icon, bool off)
{
    return symbol(t, icon, false, off ? color::Disabled : color::PrimaryLight);
}

// Green dot and text, else muted
void tileText(lv_obj_t *t, int x, int y, int width, const std::string &text, bool good)
{
    if (good)
        circle(t, x, y + 6, 8, color::GoodLight);
    line(t, good ? x + 14 : x, y, good ? width - 14 : width, text, Size::Small, good ? color::GoodLight : color::Muted);
}

} // namespace

void Ui::wideTile(lv_obj_t *t, int height, const Tile &tile)
{
    const bool off = tile.status == TileStatus::Off;
    lv_obj_align(tileIcon(t, tile.icon, off), LV_ALIGN_LEFT_MID, 16, 0);
    const int y = height / 2 - (tile.text.empty() ? 13 : 24);
    line(t, 64, y, 224, tile.title, Size::Medium, off ? color::Disabled : color::Text);
    tileText(t, 64, y + 28, 224, tile.text, tile.status == TileStatus::Good);
}

void Ui::smallTile(lv_obj_t *t, const Tile &tile)
{
    const bool off = tile.status == TileStatus::Off;
    lv_obj_set_pos(tileIcon(t, tile.icon, off), 12, 4);
    fitted(t, 12, 34, 124, tile.brief, Size::Medium, Size::Small, off ? color::Disabled : color::Text);
    tileText(t, 12, 61, 126, tile.text, tile.status == TileStatus::Good);
}

void Ui::compactTile(lv_obj_t *t, int height, const Tile &tile)
{
    const bool off = tile.status == TileStatus::Off;
    lv_obj_align(tileIcon(t, tile.icon, off), LV_ALIGN_LEFT_MID, 6, 0);
    const int y = height / 2 - (tile.text.empty() ? 10 : 20);
    line(t, 38, y, 103, tile.brief, Size::Small, off ? color::Disabled : color::Text);
    tileText(t, 38, y + 20, 103, tile.text, tile.status == TileStatus::Good);
}

void Ui::largeTile(lv_obj_t *t, const Tile &tile)
{
    const bool off = tile.status == TileStatus::Off;
    lv_obj_set_pos(tileIcon(t, tile.icon, off), 14, 8);
    lv_obj_t *l = label(t, 14, 40, 122, tile.title, Size::Medium, off ? color::Disabled : color::Text);
    lv_obj_set_height(l, 2 * lv_font_get_line_height(fonts::get(Size::Medium)));
    tileText(t, 14, 93, 122, tile.text, tile.status == TileStatus::Good);
}

// ---- Tag details

void Ui::tagScreen()
{
    const Card &card = *shownCard();
    const bool lifted = m_session.view().tag == View::Tag::None;
    statusBar();
    header(render(OSC_TR("OsdUi", "Tag")), [this] { open(Page::Start); });
    if (lifted) {
        lv_obj_t *band = box(m_screen, 12, 92, 296, 40, color::Surface, 10);
        noTagSymbol(band, 12, 12, color::Warning);
        line(band, 40, 7, 248, render(OSC_TR("OsdUi", "No longer on the reader")), Size::Medium, color::Warning);
    }
    std::vector<std::pair<std::string, Action>> buttons;
    // Kept for clones; other formats need no copy
    if (m_hooks.readBambu && card.content == Content::Bambu && !lifted)
        buttons.emplace_back(render(OSC_TR("OsdUi", "Save scan")),
                             [this] { m_session.begin(m_hooks.readBambu(), m_hooks.now()); });
    if (card.values.usable() && !newTagFormats().empty())
        //: button: its values onto another tag
        buttons.emplace_back(render(OSC_TR("OsdUi", "To a new tag")),
                             [this, values = card.values, uid = card.uid] { toNewTag(values, uid); });
    m_newSpoolShown = offersNewSpool();
    if (m_newSpoolShown)
        //: button and title: adds it in Spoolman
        buttons.emplace_back(render(OSC_TR("OsdUi", "New spool")),
                             [this, values = card.values, uid = card.uid] { openNewSpool(uid, values); });
    const int count = static_cast<int>(buttons.size()), rows = (count + 1) / 2;
    const int top = lifted ? 140 : 92;
    lv_obj_t *area = scrollArea(m_screen, 12, top, 304, (rows > 0 ? 476 - rows * 72 : 472) - top);
    int y = 0;
    const auto field = [&](const std::string &name, const std::string &value, std::uint32_t text_color) {
        fact(area, &y, name, value, text_color);
    };
    field(render(OSC_TR("OsdUi", "Warning")), render(card.warning), color::Warning);
    std::string blockers;
    for (const osc::Text &blocker : card.resetBlockers)
        blockers += (blockers.empty() ? "" : "\n") + render(blocker);
    field(render(OSC_TR("OsdUi", "Reset not possible")), blockers, color::Text);
    if (card.protection == osc::TagProtection::Password || card.protection == osc::TagProtection::Lock)
        field(render(OSC_TR("NtagProtectionBox", "Write protection")),
              render(card.protection == osc::TagProtection::Lock ? OSC_TR("OsdUi", "permanent") : OSC_TR("OsdUi", "Password")),
              color::Text);
    field(render(OSC_TR("OsdUi", "Chip")), render(card.chip), color::Text);
    field("UID", card.uid, color::Text);
    if (card.content != Content::Bambu) // told by the manufacturer
        field(render(OSC_TR("OsdUi", "Content")), contentTitle(card.content), color::Text);
    field(render(OSC_TR("OsdUi", "Details")), render(card.detail), color::Text);
    field(render(OSC_TR("OsdUi", "Brand")), card.brand, color::Text);
    field(render(OSC_TR("OsdUi", "Material")), card.material, color::Text);
    std::string shade = card.colorName;
    append(&shade, colorCode(card.colorHex));
    field(render(OSC_TR("OsdUi", "Color")), shade, color::Text);
    field(render(OSC_TR("OsdUi", "Nozzle temperature")), temperatures(card.minTemp, card.maxTemp), color::Text);
    field(render(OSC_TR("OsdUi", "Diameter")), card.diameter.empty() ? "" : decimal(card.diameter) + " mm",
          color::Text);
    field(render(OSC_TR("OsdUi", "Weight")), weight(card.weight, card.left), color::Text);
    // Rows of two; an odd first is wide
    for (int i = 0; i < count; ++i) {
        const bool wide = count % 2 && i == 0;
        const int place = i + count % 2, x = wide ? 12 : 12 + place % 2 * 154;
        auto &[text, action] = buttons[static_cast<size_t>(i)];
        tapped(button(m_screen, x, 412 - (rows - 1 - place / 2) * 72, wide ? 296 : 142, 56, text,
                      i == 0 ? color::Primary : color::Raised), std::move(action));
    }
}

// Name above its value, nothing if empty
void Ui::fact(lv_obj_t *area, int *y, const std::string &name, const std::string &value, std::uint32_t text_color,
              Action action)
{
    if (value.empty())
        return;
    lv_obj_t *r = action ? box(area, 0, *y - 4, 296, 0, color::Background) : nullptr; // below its texts
    label(area, 4, *y, 0, name, Size::Small, color::Muted);
    lv_obj_t *l = label(area, 4, *y + 20, r ? 260 : 284, value, Size::Medium, text_color);
    lv_obj_update_layout(l);
    const int height = 20 + lv_obj_get_height(l);
    if (r) {
        lv_obj_set_height(r, height + 8);
        lv_obj_align(label(r, 0, 0, 0, LV_SYMBOL_RIGHT, Size::Medium, color::Muted), LV_ALIGN_RIGHT_MID, -12, 0);
        tapped(r, std::move(action));
    }
    *y += height + 12;
}

// ---- Settings

void Ui::settingsScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Settings")), [this] { open(Page::Start); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    int y = 0;
    if (m_hooks.wifi) {
        row(list, y, 56, render(OSC_TR("OsdUi", "Wi-Fi")), wifiSetting(), true, [this] { openWifi(); });
        y += 56;
    }
    if (m_hooks.spoolman) {
        const SpoolmanView &view = m_hooks.spoolman->view();
        row(list, y, 56, "Spoolman",
            !view.server.empty() ? shownServer(view.server)
                : render(view.stored ? OSC_TR("OsdUi", "Saved server") : OSC_TR("OsdUi", "not set up")),
            true, [this] { openSpoolmanSettings(Page::Settings); });
        y += 56;
    }
    if (m_hooks.passwords) {
        //: tag passwords
        row(list, y, 56, render(OSC_TR("OsdUi", "Tag passwords")),
            render(m_hooks.passwords->stored() ? OSC_TR("OsdUi", "saved") : OSC_TR("OsdUi", "none saved")), true,
            [this] { openTagPasswords(); });
        y += 56;
    }
    if (m_hooks.databases && !usedKinds().empty()) {
        row(list, y, 56, render(OSC_TR("OsdUi", "Databases")), {}, true,
            [this] { openDatabases(Page::Settings); });
        y += 56;
    }
    const std::uint32_t known = knownModes(), shown = known & ~m_settings.hiddenModes;
    const auto count = [](std::uint32_t modes) { return static_cast<int>(std::bitset<32>(modes).count()); };
    row(list, y, 56, render(OSC_TR("OsdUi", "Start screen")),
        //: modes on the start screen: 2 of 5
        render(OSC_TR("OsdUi", "%1 of %2").arg(count(shown)).arg(count(known))), true,
        [this] { open(Page::Modes); });
    y += 56;
    row(list, y, 56, render(OSC_TR("OsdUi", "Brightness")), brightnessText(m_settings.brightness), true,
        [this] { open(Page::Brightness); });
    y += 56;
    row(list, y, 56, render(OSC_TR("OsdUi", "Display off after")), timeoutText(m_settings.offSeconds), true,
        [this] { open(Page::Timeout); });
    y += 56;
    if (m_hooks.play) {
        row(list, y, 56, render(OSC_TR("OsdUi", "Tones")), soundSetting(), true, [this] { open(Page::Sounds); });
        y += 56;
    }
    row(list, y, 56, render(OSC_TR("OsdUi", "Language")),
        texts::language() == texts::Language::German ? "Deutsch" : "English", true,
        [this] { open(Page::Language); });
    row(list, y + 56, 56, "Firmware", "v" + std::to_string(m_settings.firmware), true, [this] { openFirmware(); });
}

std::uint32_t Ui::knownModes() const
{
    return mode::OpenSpool | mode::Reset | (m_session.view().nfcV ? mode::OpenPrintTag : 0)
        | (m_hooks.spoolman ? mode::Spoolman : 0)
        | (m_hooks.cloneBambu && m_session.view().fullRaw ? mode::BambuClone : 0) | (m_hooks.tiger ? mode::TigerTag : 0);
}

osc::Text Ui::modeTitle(std::uint32_t bit)
{
    switch (bit) {
    case mode::OpenSpool:
        return OSC_TR("OsdUi", "Write OpenSpool");
    case mode::Reset:
        return osc::tagreset::Flow::title();
    case mode::OpenPrintTag:
        return OSC_TR("OsdUi", "Write OpenPrintTag");
    case mode::TigerTag:
        return OSC_TR("OsdUi", "Write TigerTag");
    case mode::BambuClone:
        return OSC_TR("OsdUi", "Write Bambu Lab");
    case mode::Spoolman:
        return osc::Text("", "Spoolman");
    }
    return {};
}

void Ui::modesScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Start screen")), [this] { leaveModes(); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    const std::uint32_t modes[] = {mode::OpenSpool,    mode::Reset,      mode::OpenPrintTag,
                                   mode::TigerTag,     mode::BambuClone, mode::Spoolman};
    int index = 0;
    for (const std::uint32_t bit : modes) {
        if (!(knownModes() & bit))
            continue;
        choice(list, index++, render(modeTitle(bit)), isOffered(bit), [this, changed = bit] {
            m_settings.hiddenModes ^= changed;
            m_hooks.setHiddenModes(m_settings.hiddenModes);
            m_addedModes = (m_addedModes ^ changed) & ~m_settings.hiddenModes;
            m_stale = true;
        });
    }
}

// Seen at once, the page stays
void Ui::brightnessScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Brightness")), [this] { open(Page::Settings); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    for (int level = 1; level <= MaxBrightness; ++level) {
        choice(list, level - 1, brightnessText(level), level == m_settings.brightness, [this, level] {
            m_settings.brightness = level;
            m_hooks.setBrightness(level);
            m_stale = true;
        });
    }
}

void Ui::timeoutScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Display off after")), [this] { open(Page::Settings); });
    lv_obj_t *list = scrollArea(m_screen, 12, 84, 304, 392);
    for (size_t i = 0; i < std::size(Timeouts); ++i) {
        const std::uint32_t seconds = Timeouts[i];
        choice(list, static_cast<int>(i), timeoutText(seconds), seconds == m_settings.offSeconds, [this, seconds] {
            m_settings.offSeconds = seconds;
            m_hooks.setOffSeconds(seconds);
            open(Page::Settings);
        });
    }
}

void Ui::languageScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Language")), [this] { open(Page::Settings); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    // Each language under its own name
    const std::pair<texts::Language, const char *> languages[] = {{texts::Language::English, "English"},
                                                                  {texts::Language::German, "Deutsch"}};
    int index = 0;
    for (const auto &[language, name] : languages) {
        const texts::Language l = language;
        choice(list, index++, name, l == texts::language(), [this, l] {
            texts::setLanguage(l);
            m_hooks.setLanguage(l);
            open(Page::Settings);
        });
    }
}

// ---- Process of a mode

void Ui::emblem(int y, Tone tone, const char *icon, const std::string &title)
{
    const std::uint32_t background = tone == Tone::Good      ? color::Good
                                     : tone == Tone::Warning ? color::Warning
                                     : tone == Tone::Bad     ? color::Danger
                                                             : color::Raised;
    lv_obj_t *c = circle(m_screen, 112, y, 96, background);
    lv_obj_center(symbol(c, icon, true, tone == Tone::Warning ? color::Background : color::White));
    centered(m_screen, y + 108, title, Size::Large, color::Text);
}

// What is written
void Ui::subjectBand()
{
    const Subject &subject = m_session.view().subject;
    lv_obj_t *band = box(m_screen, 12, 92, 296, 48, color::Raised, 10);
    lv_obj_t *dot = circle(band, 12, 12, 24, parseColor(subject.colorHex, color::Background));
    outline(dot, 1, color::Line);
    fitted(band, 48, 11, 236, subject.text, Size::Medium, Size::Small, color::Text);
}

// Reasons or message; the tag after a refusal
void Ui::result(int y, int height, const std::string &link, Action action)
{
    const View &view = m_session.view();
    lv_obj_t *area = scrollArea(m_screen, 12, y, 304, height);
    const bool done = view.state == View::State::Done;
    int next = 0;
    const auto add = [&](const std::string &text, std::uint32_t text_color) {
        lv_obj_t *l = label(area, 4, next, 288, text, Size::Small, text_color);
        if (done)
            lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_update_layout(l);
        next += lv_obj_get_height(l) + 6;
    };
    std::string text;
    if (view.state == View::State::Refused) {
        std::string found = render(view.card.chip);
        append(&found, view.card.uid.empty() ? std::string() : contentTitle(view.card.content));
        if (!found.empty())
            add(found, color::Muted);
        for (const osc::Text &reason : view.reasons)
            text += (text.empty() ? "• " : "\n• ") + render(reason);
    } else {
        text = render(view.message);
    }
    if (!view.caution.isEmpty())
        add(render(view.caution), color::Warning);
    if (!text.empty())
        add(text, color::Text);
    if (link.empty())
        return;
    lv_obj_t *more = box(area, 0, next, 296, 44, color::Surface, 8);
    line(more, 12, 9, 244, link, Size::Medium, color::Text);
    label(more, 268, 9, 0, LV_SYMBOL_RIGHT, Size::Medium, color::Muted);
    tapped(more, std::move(action));
}

void Ui::reset(const std::string &uid)
{
    m_link = Link::None; // that tag stays empty
    const std::string spared = m_session.spared();
    m_session.leave(m_hooks.now());
    m_session.spare(spared);
    m_session.begin(resetMode(uid, m_hooks.passwords), m_hooks.now());
}

void Ui::processScreen()
{
    if (m_link == Link::Started)
        return linkScreen();
    const View &view = m_session.view();
    const auto now = [this] { return m_hooks.now(); };
    const Action leave = [this, now] { m_session.leave(now()); };
    const Action again = [this, now] { m_session.retry(now()); };
    const bool running =
        view.state == View::State::Wait || view.state == View::State::Check || view.state == View::State::Write;
    const bool subject = !view.subject.text.empty();
    const int top = subject ? 148 : 96;
    const int below = top + 144, height = 404 - below;
    statusBar();
    header(render(view.title), view.state == View::State::Write ? Action() : leave, render(view.subtitle));
    if (subject)
        subjectBand();
    if (running) {
        const bool wait = view.state == View::State::Wait;
        const bool write = view.state == View::State::Write;
        emblem(top, view.lost ? Tone::Warning : Tone::Neutral,
               wait || view.lost ? LV_SYMBOL_DOWN : write ? LV_SYMBOL_EDIT : LV_SYMBOL_EYE_OPEN,
               wait    ? view.otherTag ? render(OSC_TR("OsdUi", "Place another tag"))
                                       : render(OSC_TR("OsdUi", "Place the tag"))
               : view.lost     ? render(OSC_TR("OsdUi", "Hold the tag to the reader again"))
               : write         ? render(OSC_TR("OsdUi", "Writing"))
               : view.writes   ? render(OSC_TR("OsdUi", "Checking the tag"))
                               : render(OSC_TR("OsdUi", "Reading the tag")));
        if (!wait)
            progress(below + (view.lost ? 34 : 4)); // two lines
        else if (view.sparedTag)
            lv_obj_set_style_text_align(
                label(m_screen, 16, below + 4, 288,
                      render(OSC_TR("OsdUi", "The tag the values come from is still on the reader.")), Size::Small,
                      color::Muted), LV_TEXT_ALIGN_CENTER, 0);
        if (write) {
            lv_obj_t *hint = box(m_screen, 12, 0, 296, 0, color::Surface, 8);
            lv_obj_t *l = label(hint, 16, 10, 268, render(view.keepHint), Size::Small, color::Text);
            lv_obj_update_layout(l);
            const int hintHeight = lv_obj_get_height(l) + 20;
            lv_obj_set_size(hint, 296, hintHeight);
            lv_obj_set_y(hint, 468 - hintHeight);
            box(hint, 0, 0, 4, hintHeight, color::Warning);
        } else {
            actionButton(0, 1, render(OSC_TR("OsdUi", "Cancel")), color::Raised, leave);
        }
        return;
    }
    // Its UID may be on that tag now
    if (m_page == Page::CloneSource && (view.state == View::State::Done || view.state == View::State::Failed))
        m_source.used = true;
    if (view.state == View::State::Done) {
        const bool caution = !view.caution.isEmpty();
        emblem(top, caution ? Tone::Warning : Tone::Good, caution ? LV_SYMBOL_WARNING : LV_SYMBOL_OK,
               render(OSC_TR("OsdUi", "Done")));
        if (!view.cloneUid.empty() && canClone())
            result(below, height, render(OSC_TR("OsdUi", "Clone this tag")), [this, uid = view.cloneUid] { cloneRead(uid); });
        else if (const osc::spoolman::Spool *spool = spoolOfSpared())
            //: the tag just written; %1 = "spool #17"
            result(below, height, render(OSC_TR("OsdUi", "Link to %1").arg(tagOwner())),
                   [this, spool = *spool, uid = view.card.uid] { linkTo(spool, uid); });
        else
            result(below, height);
        actionButton(0, view.repeats ? 2 : 1, "OK", view.repeats ? color::Raised : color::Primary, leave);
        if (view.repeats)
            actionButton(1, 2, render(OSC_TR("OsdUi", "Next tag")), color::Primary, again);
        return;
    }
    const bool refused = view.state == View::State::Refused;
    emblem(top, refused ? Tone::Warning : Tone::Bad, refused ? LV_SYMBOL_WARNING : LV_SYMBOL_CLOSE,
           !refused      ? render(OSC_TR("OsdUi", "Not done"))
           : view.writes ? render(OSC_TR("OsdUi", "Nothing written"))
                         : render(OSC_TR("OsdUi", "Not saved")));
    // Resetting helps some tags, not too long data
    const bool canReset = !view.resetUid.empty() && isOffered(mode::Reset);
    // A stopped clone may have either UID
    const Action resetIt = [this, uid = view.uidMayDiffer ? std::string() : view.resetUid] { reset(uid); };
    result(below, height, canReset && subject ? render(modeTitle(mode::Reset)) : std::string(), resetIt);
    actionButton(0, 2, render(OSC_TR("OsdUi", "Back")), color::Raised, leave);
    if (canReset && !subject)
        actionButton(1, 2, render(modeTitle(mode::Reset)), color::Primary, resetIt);
    else
        actionButton(1, 2, render(OSC_TR("OsdUi", "Try again")), color::Primary, again);
}

void Ui::questionScreen(const osc::Question &q, std::function<void(bool)> answer)
{
    const bool warning = q.kind == osc::Question::Kind::Warning;
    statusBar();
    lv_obj_t *band = box(m_screen, 0, 28, 320, 56, warning ? color::Danger : color::Primary);
    lv_obj_t *icon = symbol(band, warning ? LV_SYMBOL_WARNING : LV_SYMBOL_BELL, false, color::White);
    lv_obj_align(icon, LV_ALIGN_LEFT_MID, 16, 0);
    fitted(band, 60, 14, 252, render(q.title), Size::Large, Size::Medium, color::White);

    const bool tick = !q.checkText.isEmpty();
    lv_obj_t *area = scrollArea(m_screen, 12, 92, 304, tick ? 168 : 240);
    label(area, 4, 0, 288, render(q.text), Size::Small, color::Text);

    // "Cancel" stays in place: late taps never accept
    actionButton(0, 1, q.acceptText.isEmpty() ? render(OSC_TR("OsdUi", "No")) : render(OSC_TR("OsdUi", "Cancel")),
                 color::Raised, [answer] { answer(false); });
    lv_obj_t *yes = button(m_screen, 12, 340, 296, 56,
                           q.acceptText.isEmpty() ? render(OSC_TR("OsdUi", "Yes")) : render(q.acceptText),
                           warning ? color::Danger : color::Primary);
    tapped(yes, [answer] { answer(true); });
    if (!tick)
        return;
    // Accepting needs the check mark
    lv_obj_t *r = box(m_screen, 12, 268, 296, 64, color::Surface, 10);
    lv_obj_t *b = box(r, 12, 18, 28, 28, color::Surface, 6);
    outline(b, 2, color::Muted);
    lv_obj_t *mark = label(b, 0, 0, 0, LV_SYMBOL_OK, Size::Small, color::White);
    lv_obj_center(mark);
    lv_obj_set_hidden(mark, true);
    lv_obj_align(label(r, 0, 0, 238, render(q.checkText), Size::Small, color::Text), LV_ALIGN_LEFT_MID, 52, 0);
    lv_obj_set_state(yes, LV_STATE_DISABLED, true);
    lv_obj_set_style_bg_color(yes, lv_color_hex(color::Raised), LV_STATE_DISABLED);
    lv_obj_set_style_opa(yes, LV_OPA_50, LV_STATE_DISABLED);
    m_actions.push_back([this, b, mark, yes] {
        if (tooEarly())
            return;
        const bool on = lv_obj_is_hidden(mark);
        lv_obj_set_hidden(mark, !on);
        lv_obj_set_style_bg_color(b, lv_color_hex(on ? color::Danger : color::Surface), 0);
        lv_obj_set_state(yes, LV_STATE_DISABLED, !on);
    });
    onClick(
        r, [](lv_event_t *e) { (*static_cast<Action *>(lv_event_get_user_data(e)))(); }, &m_actions.back());
}

} // namespace osd::ui
