#include "OsdUi.h"
#include "OsdWidgets.h"

#include <utility>

// First start: language, card, Wi-Fi, tags, databases
namespace osd::ui {

namespace {

using texts::render;

constexpr std::pair<std::uint32_t, DataKind> TagModes[] = {{mode::OpenSpool, DataKind::OpenSpool},
                                                           {mode::OpenPrintTag, DataKind::OpenPrintTag},
                                                           {mode::TigerTag, DataKind::TigerTag},
                                                           {mode::BambuClone, DataKind::Bambu}};

} // namespace

std::uint32_t Ui::possibleModes() const
{
    return knownModes() | (m_readerKnown ? 0 : mode::OpenPrintTag | (m_hooks.cloneBambu ? mode::BambuClone : 0));
}

std::vector<DataKind> Ui::kindsOf(std::uint32_t modes) const
{
    std::vector<DataKind> kinds;
    for (const auto &[bit, kind] : TagModes) {
        if (modes & bit)
            kinds.push_back(kind);
    }
    return kinds;
}

std::vector<DataKind> Ui::usedKinds() const
{
    return kindsOf(possibleModes() & ~m_settings.hiddenModes);
}

void Ui::startSetup()
{
    m_setup = true;
    // Chosen before the power was lost
    std::uint32_t all = 0;
    for (const auto &[bit, kind] : TagModes)
        all |= bit;
    if (m_settings.hiddenModes & all)
        m_setupTags = all & ~m_settings.hiddenModes;
    open(Page::SetupLanguage);
}

void Ui::endSetup()
{
    m_setup = false;
    m_hooks.endSetup();
    if (m_hooks.databases && m_hooks.databases->view().state != DataView::State::Loading)
        m_hooks.databases->cancel(); // its last message
    open(Page::Start);
}

void Ui::setupLanguageScreen()
{
    statusBar();
    centered(m_screen, 120, "OmniSpool", Size::Large, color::Text);
    const std::pair<texts::Language, const char *> languages[] = {{texts::Language::English, "English"},
                                                                  {texts::Language::German, "Deutsch"}};
    int y = 200;
    for (const auto &[language, name] : languages) {
        tapped(button(m_screen, 12, y, 296, 64, name, color::Raised), [this, l = language] {
            texts::setLanguage(l);
            m_hooks.setLanguage(l);
            openSetupCard();
        });
        y += 76;
    }
}

// Before Wi-Fi: its password needs the card
void Ui::openSetupCard()
{
    m_cardStep = CardStep::Look;
    open(Page::SetupCard);
}

void Ui::setupCardScreen()
{
    const auto to = [this](CardStep step) {
        return [this, step] {
            m_cardStep = step;
            m_stale = true;
        };
    };
    const osc::Text format = OSC_TR("OsdUi", "Format");
    if (m_cardStep == CardStep::Ask) {
        osc::Question question;
        question.kind = osc::Question::Kind::Warning;
        question.title = OSC_TR("OsdUi", "Format the card?");
        question.text = OSC_TR("OsdUi", "Everything on it will be deleted.");
        question.acceptText = format;
        return questionScreen(question, [to](bool yes) { to(yes ? CardStep::Format : CardStep::Look)(); });
    }
    statusBar();
    if (m_cardStep == CardStep::Format) {
        header(render(OSC_TR("OsdUi", "microSD card")), nullptr);
        emblem(120, Tone::Neutral, LV_SYMBOL_SD_CARD, render(OSC_TR("OsdUi", "Formatting ...")));
        centered(m_screen, 290, render(OSC_TR("OsdUi", "Leave the card in.")), Size::Small, color::Muted);
        return;
    }
    header(render(OSC_TR("OsdUi", "microSD card")), [this] { open(Page::SetupLanguage); });
    const auto next = [this] { m_hooks.wifi ? openWifi() : open(Page::SetupTags); };
    const Storage::State state = m_hooks.card();
    const std::string skip = render(OSC_TR("OsdUi", "Skip"));
    if (m_cardStep == CardStep::Failed || state == Storage::State::NoCard) {
        const bool failed = m_cardStep == CardStep::Failed;
        emblem(120, failed ? Tone::Bad : Tone::Neutral, LV_SYMBOL_SD_CARD,
               render(failed ? OSC_TR("OsdUi", "The card could not be formatted.") : OSC_TR("OsdUi", "Insert a microSD card.")));
        if (!failed)
            centered(m_screen, 290, render(OSC_TR("OsdUi", "Databases and passwords are saved on it.")), Size::Small, color::Muted);
        actionButton(0, 2, skip, color::Raised, next);
        actionButton(1, 2, render(OSC_TR("OsdUi", "Try again")), color::Primary, to(CardStep::Look));
    } else if (state == Storage::State::NoFileSystem) {
        emblem(120, Tone::Warning, LV_SYMBOL_SD_CARD, render(OSC_TR("OsdUi", "The card must be formatted.")));
        actionButton(0, 2, skip, color::Raised, next);
        actionButton(1, 2, render(format), color::Primary, to(CardStep::Ask));
    } else {
        emblem(120, Tone::Good, LV_SYMBOL_SD_CARD, render(OSC_TR("OsdUi", "The card is ready.")));
        actionButton(0, 2, render(format), color::Raised, to(CardStep::Ask));
        actionButton(1, 2, render(OSC_TR("OsdUi", "Next")), color::Primary, next);
    }
}

void Ui::formatCard()
{
    m_cardStep = m_hooks.formatCard() ? CardStep::Look : CardStep::Failed;
    m_stale = true;
}

// Nothing ticked: the start screen shows all
void Ui::setupTagsScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Your tags")), [this] { m_hooks.wifi ? openWifi() : openSetupCard(); });
    label(m_screen, 24, 92, 280, render(OSC_TR("OsdUi", "Which ones do you use?")), Size::Small, color::Muted);
    lv_obj_t *list = box(m_screen, 12, 120, 296, 4 * 56, color::Background);
    int index = 0;
    std::uint32_t all = 0;
    for (const auto &[bit, kind] : TagModes) {
        if (!(possibleModes() & bit))
            continue;
        all |= bit;
        choice(list, index++, osc::database::title(kind), (m_setupTags & bit) != 0, [this, b = bit] {
            m_setupTags ^= b;
            m_stale = true;
        });
    }
    label(m_screen, 24, 120 + index * 56 + 12, 280, render(OSC_TR("OsdUi", "You can change this in the settings.")), Size::Small,
          color::Muted);
    const bool any = (m_setupTags & all) != 0;
    actionButton(0, 1, render(any ? OSC_TR("OsdUi", "Next") : OSC_TR("OsdUi", "Skip")), any ? color::Primary : color::Raised,
                 [this, all, any] {
                     m_settings.hiddenModes &= ~all;
                     if (any)
                         m_settings.hiddenModes |= all & ~m_setupTags;
                     m_hooks.setHiddenModes(m_settings.hiddenModes);
                     const bool hasWifi = m_hooks.wifi && m_hooks.wifi->view().state != WifiView::State::Off;
                     any && hasWifi && m_hooks.databases ? openDatabases(Page::Start) : endSetup();
                 });
}

} // namespace osd::ui
