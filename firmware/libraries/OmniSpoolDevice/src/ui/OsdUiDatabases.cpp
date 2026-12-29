#include "OsdUi.h"

#include "OsdFormat.h"
#include "OsdWidgets.h"

#include <algorithm>
#include <utility>

// Tag type data, from the internet or PC
namespace osd::ui {

namespace {

using State = DataView::State;
using texts::render;

constexpr int RowHeight = 56, Below = 92 + 4 * RowHeight + 8;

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

// Before the time; an incomplete index has none
std::string Ui::databaseDate(DataKind kind) const
{
    const Databases::Entry &entry = m_hooks.databases->entry(kind);
    if (entry.builtIn)
        return render(OSC_TR("OsdUi", "built in"));
    if (entry.date.empty())
        return render(OSC_TR("OsdUi", "not loaded"));
    return entry.date == osc::tigerdb::PartialDate ? render(OSC_TR("OsdUi", "incomplete")) : entry.date.substr(0, 10);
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
    header(render(OSC_TR("OsdUi", "Databases")), [this] { leaveDatabases(); },
           pc ? render(OSC_TR("OsdUi", "From the PC")) : std::string());
    lv_obj_t *list = box(m_screen, 12, 92, 296, 4 * RowHeight, color::Background);
    int y = 0;
    for (const DataKind kind : osc::database::Kinds) {
        const Action load = [this, kind] { loadDatabases({kind}); };
        row(list, y, RowHeight, osc::database::title(kind), databaseDate(kind), !loads, loads ? Action() : load, LV_SYMBOL_DOWNLOAD);
        y += RowHeight;
    }
    if (loads) {
        m_loadBar = lv_bar_create(m_screen);
        styleBar(m_loadBar, Below + 6);
        m_loadText = centered(m_screen, Below + 20, "", Size::Medium, color::Text);
        m_loadLeft = centered(m_screen, Below + 50, "", Size::Small, color::Muted);
        showDatabaseLoaded();
        if (!pc)
            actionButton(0, 1, render(OSC_TR("OsdUi", "Cancel")), color::Raised, [this] { m_hooks.databases->cancel(); });
        return;
    }
    lv_obj_t *area = scrollArea(m_screen, 12, Below, 304, 404 - Below);
    std::string text;
    for (const DataReply::Failed &failed : view.failed)
        text += (text.empty() ? "" : "\n") + failedText(failed);
    if (view.state == State::Done)
        text = render(view.changed ? OSC_TR("OsdUi", "The update worked.") : OSC_TR("OsdUi", "No update needed."));
    label(area, 4, 0, 284, text, Size::Small, view.state == State::Done ? color::GoodLight : color::Warning);
    actionButton(0, 1, render(OSC_TR("OsdUi", "Load all")), color::Primary,
                 [this] { loadDatabases({std::begin(osc::database::Kinds), std::end(osc::database::Kinds)}); });
}

void Ui::showDatabaseLoaded()
{
    const DataView &view = m_hooks.databases->view();
    const DataProgress &now = view.progress;
    const char *const title = osc::database::title(now.kind);
    // The PC sends TigerTag in many small files
    const bool files = view.state == State::FromPc && now.kind == DataKind::TigerTag;
    const bool known = now.total > 0 && !files;
    lv_obj_set_hidden(m_loadBar, !known);
    lv_bar_set_range(m_loadBar, 0, static_cast<std::int32_t>(now.total / 100));
    lv_bar_set_value(m_loadBar, static_cast<std::int32_t>(now.done / 100), LV_ANIM_OFF);
    if (files)
        setText(m_loadText, render(OSC_TR("OsdUi", "%1: file %2").arg(title).arg(view.files)));
    else if (known) {
        const std::size_t size = now.total - now.work;
        setText(m_loadText, render(OSC_TR("OsdUi", "%1: %2 of %3 MB")
                                       .arg(title)
                                       .arg(megabytes(static_cast<std::uint32_t>(std::min(now.done, size))))
                                       .arg(megabytes(static_cast<std::uint32_t>(size)))));
    } else
        setText(m_loadText, std::string(title) + " ...");
    setText(m_loadLeft, known ? render(view.left) : std::string());
}

} // namespace osd::ui
