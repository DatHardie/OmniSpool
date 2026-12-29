#include "OsdUi.h"

#include "OsdFormat.h"
#include "OsdWidgets.h"

#include <algorithm>
#include <iterator>
#include <utility>

// Tag type data, from the internet or PC
namespace osd::ui {

namespace {

using State = DataView::State;
using texts::render;

constexpr int RowHeight = 56;

void setText(lv_obj_t *label, const std::string &text)
{
    if (text != lv_label_get_text(label)) // else drawn again
        lv_label_set_text(label, text.c_str());
}

std::string failedText(const DataReply::Failed &failed)
{
    std::string text;
    for (const DataKind kind : failed.kinds)
        text += (text.empty() ? "" : ", ") + std::string(osc::database::title(kind));
    return text + (text.empty() ? "" : ": ") + render(failed.error);
}

} // namespace

void Ui::openDatabases(Page from)
{
    m_databasesFrom = from;
    m_hooks.databases->look(); // the card may be another one
    open(Page::Databases);
}

// Loading goes on without this page
void Ui::leaveDatabases()
{
    if (m_hooks.databases->view().state != State::Loading)
        m_hooks.databases->cancel();
    m_databasesFrom == Page::CloneMaterials ? openCollection() : open(m_databasesFrom);
}

bool Ui::hasDatabase(DataKind kind) const
{
    const Databases::Entry &entry = m_hooks.databases->entry(kind);
    return entry.builtIn || (entry.isComplete && !entry.date.empty());
}

// Tag types just added: offers what is missing
void Ui::leaveModes()
{
    m_addedKinds.clear();
    const std::vector<DataKind> kinds = kindsOf(std::exchange(m_addedModes, 0));
    if (!kinds.empty() && m_hooks.databases && m_hooks.wifi && m_hooks.wifi->view().state != WifiView::State::Off) {
        m_hooks.databases->look(); // the card may be another one
        std::copy_if(kinds.begin(), kinds.end(), std::back_inserter(m_addedKinds), [this](DataKind kind) { return !hasDatabase(kind); });
    }
    open(m_addedKinds.empty() ? Page::Settings : Page::AskLoad);
}

void Ui::askLoadScreen()
{
    std::string names;
    for (const DataKind kind : m_addedKinds)
        names += (names.empty() ? "" : ", ") + std::string(osc::database::title(kind));
    osc::Question question;
    question.title = OSC_TR("OsdUi", "Load now?");
    question.text = OSC_TR("OsdUi", "Database not loaded yet: %1").arg(names);
    questionScreen(question, [this](bool yes) {
        if (!yes)
            return open(Page::Settings);
        m_nextKinds.insert(m_nextKinds.end(), m_addedKinds.begin(), m_addedKinds.end());
        openDatabases(Page::Settings);
    });
}

void Ui::loadNext()
{
    const State state = m_hooks.databases->view().state;
    if (state == State::Loading || state == State::FromPc)
        return;
    std::vector<DataKind> kinds;
    for (const DataKind kind : std::exchange(m_nextKinds, {})) {
        if (!hasDatabase(kind) && std::find(kinds.begin(), kinds.end(), kind) == kinds.end())
            kinds.push_back(kind);
    }
    if (!kinds.empty())
        loadDatabases(std::move(kinds));
}

std::string Ui::databaseDate(DataKind kind) const
{
    const Databases::Entry &entry = m_hooks.databases->entry(kind);
    if (entry.builtIn)
        return render(OSC_TR("OsdUi", "built in"));
    if (entry.date.empty())
        return render(OSC_TR("OsdUi", "not loaded"));
    return entry.isComplete ? entry.date.substr(0, 10) : render(OSC_TR("OsdUi", "incomplete"));
}

void Ui::loadDatabases(std::vector<DataKind> kinds)
{
    m_hooks.databases->start(std::move(kinds), m_hooks.wifi && m_hooks.wifi->view().state == WifiView::State::Connected);
}

void Ui::databasesScreen()
{
    const DataView &view = m_hooks.databases->view();
    const bool pc = view.state == State::FromPc, loads = pc || view.state == State::Loading;
    statusBar();
    header(render(OSC_TR("OsdUi", "Databases")), [this] {
        if (!m_setup)
            return leaveDatabases();
        m_hooks.databases->cancel(); // other tags maybe
        open(Page::SetupTags);
    },
           pc ? render(OSC_TR("OsdUi", "From the PC")) : std::string());
    const std::vector<DataKind> kinds = usedKinds();
    const int below = 92 + static_cast<int>(kinds.size()) * RowHeight + 8;
    lv_obj_t *list = box(m_screen, 12, 92, 296, below - 100, color::Background);
    int y = 0;
    for (const DataKind kind : kinds) {
        const Action load = [this, kind] { loadDatabases({kind}); };
        const bool now = loads && view.progress.kind == kind;
        row(list, y, RowHeight, osc::database::title(kind), now ? render(OSC_TR("OsdUi", "loading ...")) : databaseDate(kind), !loads, loads ? Action() : load, LV_SYMBOL_DOWNLOAD);
        y += RowHeight;
    }
    if (loads) {
        m_loadBar = lv_bar_create(m_screen);
        styleBar(m_loadBar, below + 6);
        m_loadText = centered(m_screen, below + 20, "", Size::Medium, color::Text);
        m_loadLeft = centered(m_screen, below + 50, "", Size::Small, color::Muted);
        showDatabaseLoaded();
        if (m_setup)
            actionButton(0, 1, render(OSC_TR("OsdUi", "Start screen")), color::Primary, [this] { endSetup(); });
        else if (!pc)
            actionButton(0, 1, render(OSC_TR("OsdUi", "Cancel")), color::Raised, [this] {
                m_nextKinds.clear();
                m_hooks.databases->cancel();
            });
        return;
    }
    lv_obj_t *area = scrollArea(m_screen, 12, below, 304, 404 - below);
    std::string text;
    for (const DataReply::Failed &failed : view.failed)
        text += (text.empty() ? "" : "\n") + failedText(failed);
    if (view.state == State::Done)
        text = render(view.changed ? OSC_TR("OsdUi", "Loaded.") : OSC_TR("OsdUi", "No update needed."));
    label(area, 4, 0, 284, text, Size::Small, view.state == State::Done ? color::GoodLight : color::Warning);
    const bool isThere = std::all_of(kinds.begin(), kinds.end(), [this](DataKind kind) { return hasDatabase(kind); });
    const Action load = [this, kinds] { loadDatabases(kinds); };
    if (m_setup && isThere)
        return void(actionButton(0, 1, render(OSC_TR("OsdUi", "Start screen")), color::Primary, [this] { endSetup(); }));
    if (kinds.empty()) // the PC sent others
        return;
    if (m_setup)
        actionButton(0, 2, render(OSC_TR("OsdUi", "Later")), color::Raised, [this] { endSetup(); });
    actionButton(m_setup ? 1 : 0, m_setup ? 2 : 1, render(isThere ? OSC_TR("OsdUi", "Update") : OSC_TR("OsdUi", "Load")),
                 color::Primary, load);
}

void Ui::showDatabaseLoaded()
{
    const DataView &view = m_hooks.databases->view();
    const DataProgress &now = view.progress;
    const char *const title = osc::database::title(now.kind);
    const bool known = now.total > 0;
    lv_obj_set_hidden(m_loadBar, !known);
    lv_bar_set_range(m_loadBar, 0, static_cast<std::int32_t>(now.total / 100));
    lv_bar_set_value(m_loadBar, static_cast<std::int32_t>(now.done / 100), LV_ANIM_OFF);
    if (known)
        setText(m_loadText, render(OSC_TR("OsdUi", "%1: %2 of %3 MB")
                                       .arg(title)
                                       .arg(megabytes(static_cast<std::uint32_t>(now.done)))
                                       .arg(megabytes(static_cast<std::uint32_t>(now.total)))));
    else
        setText(m_loadText, std::string(title) + " ...");
    setText(m_loadLeft, known ? render(view.left) : std::string());
}

} // namespace osd::ui
