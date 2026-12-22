// Picks the dump for a Bambu Lab clone
#include "OsdUi.h"

#include "OsdFormat.h"
#include "OsdWidgets.h"

#include <algorithm>
#include <utility>

namespace osd::ui {

namespace {

using texts::render;
using Node = DumpIndex::Node;

constexpr std::uint32_t MaxDraws = 3; // files that cannot be cloned

std::string dumpCount(std::size_t count)
{
    return render(OSC_TR("OsdUi", "Dumps: %1").arg(static_cast<int>(count)));
}

// On the tag: 2024_07_15_09_30
std::string dateText(std::string date)
{
    constexpr std::pair<std::size_t, char> Signs[] = {{4, '-'}, {7, '-'}, {10, ' '}, {13, ':'}};
    for (const auto &[at, sign] : Signs) {
        if (at < date.size() && date[at] == '_')
            date[at] = sign;
    }
    return date;
}

} // namespace

bool Ui::canClone() const
{
    return m_hooks.cloneBambu && m_hooks.dumps && m_session.view().fullRaw && isOffered(mode::BambuClone);
}

// Each time anew: the card may be another one
void Ui::openCollection()
{
    m_dumps.clear();
    m_dumpsError = {};
    m_loading = true;
    open(Page::CloneMaterials);
}

void Ui::loadCollection()
{
    m_loading = false;
    m_stale = true;
    m_dumpsError = cardError(m_hooks.dumps->state());
    if (!m_dumpsError.isEmpty())
        return;
    const Storage::Read read = m_hooks.dumps->readIndex(&m_dumps);
    if (read == Storage::Read::Missing)
        m_dumpsError = OSC_TR("OsdUi", "The dump collection is missing on the microSD card. Copy the folder "
                                       "data/bambu_dumps of OmniSpool into the folder OmniSpool of the card.");
    else if (read == Storage::Read::Failed || m_dumps.materials().empty())
        m_dumpsError = OSC_TR("OsdUi", "The file index.json of the dump collection cannot be read. Copy the folder "
                                       "data/bambu_dumps of OmniSpool again.");
}

void Ui::collectionList(const std::string &title, const std::string &subtitle, Action back, int count, List::Fill fill,
                        std::function<void(int)> pick)
{
    statusBar();
    header(title, std::move(back), subtitle);
    m_list = std::make_unique<List>(m_screen, 92, 388, std::move(fill), [this, pick = std::move(pick)](int index) {
        m_pending = [pick, index] { pick(index); };
    });
    m_list->setCount(count, 0);
}

void Ui::cloneMaterialsScreen()
{
    const std::string title = render(OSC_TR("OsdUi", "Clone Bambu"));
    const Action back = [this] { open(Page::Start); };
    if (m_loading || !m_dumpsError.isEmpty()) {
        statusBar();
        header(title, back);
        if (m_loading)
            return emblem(120, Tone::Neutral, LV_SYMBOL_SD_CARD, render(OSC_TR("OsdUi", "Reading the card ...")));
        emblem(88, Tone::Warning, LV_SYMBOL_WARNING, render(OSC_TR("OsdUi", "No collection")));
        lv_obj_t *area = scrollArea(m_screen, 12, 232, 304, 168);
        label(area, 4, 0, 288, render(m_dumpsError), Size::Small, color::Text);
        actionButton(0, 2, render(OSC_TR("OsdUi", "Own scans")), color::Raised, [this] { openScans(); });
        actionButton(1, 2, render(OSC_TR("OsdUi", "Try again")), color::Primary, [this] { openCollection(); });
        return;
    }
    const auto &materials = m_dumps.materials();
    const int count = static_cast<int>(materials.size());
    const auto fill = [this, &materials](int index, List::Row *r) {
        if (index == static_cast<int>(materials.size())) {
            r->name = render(OSC_TR("OsdUi", "Own scans"));
            return;
        }
        const Node &material = materials[static_cast<std::size_t>(index)];
        r->name = m_dumps.name(material);
        r->detail = dumpCount(m_dumps.uidsOfMaterial(material));
    };
    collectionList(title, render(OSC_TR("OsdUi", "Material")), back, count + 1, fill, [this, count](int index) {
        index == count ? openScans() : openCloneTypes(static_cast<std::uint32_t>(index));
    });
}

void Ui::openCloneTypes(std::uint32_t material)
{
    m_dumpMaterial = material;
    const Node &node = m_dumps.materials()[material];
    node.count == 1 ? openCloneColors(node.first) : open(Page::CloneTypes);
}

void Ui::cloneTypesScreen()
{
    const Node material = m_dumps.materials()[m_dumpMaterial];
    const auto fill = [this, material](int index, List::Row *r) {
        const Node &type = m_dumps.types()[material.first + static_cast<std::uint32_t>(index)];
        r->name = m_dumps.name(type);
        r->detail = dumpCount(m_dumps.uidsOfType(type));
    };
    collectionList(render(OSC_TR("OsdUi", "Type")), m_dumps.name(material), [this] { open(Page::CloneMaterials); },
                   static_cast<int>(material.count), fill, [this, material](int index) {
                       openCloneColors(material.first + static_cast<std::uint32_t>(index));
                   });
}

void Ui::openCloneColors(std::uint32_t type)
{
    m_dumpType = type;
    const Node &node = m_dumps.types()[type];
    m_dumpColor = node.first;
    if (node.count > 1)
        return open(Page::CloneColors);
    drawSource();
    open(Page::CloneSource);
}

void Ui::cloneColorsScreen()
{
    const Node type = m_dumps.types()[m_dumpType];
    const auto fill = [this, type](int index, List::Row *r) {
        const Node &color = m_dumps.colors()[type.first + static_cast<std::uint32_t>(index)];
        r->name = m_dumps.name(color);
        r->detail = dumpCount(color.count);
    };
    const bool types = m_dumps.materials()[m_dumpMaterial].count > 1;
    collectionList(render(OSC_TR("OsdUi", "Color")), m_dumps.name(type),
                   [this, types] { open(types ? Page::CloneTypes : Page::CloneMaterials); },
                   static_cast<int>(type.count), fill, [this, type](int index) {
                       m_dumpColor = type.first + static_cast<std::uint32_t>(index);
                       drawSource();
                       open(Page::CloneSource);
                   });
}

void Ui::openScans()
{
    m_scans.clear();
    std::vector<std::string> uids;
    const Storage::Read read = m_hooks.dumps->scans(&uids);
    m_scansError = cardError(m_hooks.dumps->state());
    if (m_scansError.isEmpty() && (read == Storage::Read::Missing || (read == Storage::Read::Ok && uids.empty())))
        m_scansError = OSC_TR("OsdUi", "No own scans yet. \"Read Bambu\" saves them on the microSD card.");
    else if (m_scansError.isEmpty() && read == Storage::Read::Failed)
        m_scansError = OSC_TR("OsdUi", "The own scans on the microSD card cannot be read.");
    m_scans.reserve(uids.size());
    for (std::string &uid : uids) {
        m_scans.emplace_back();
        m_scans.back().uid = std::move(uid);
    }
    open(Page::CloneScans);
}

// One file per turn
void Ui::loadScan()
{
    const int index = std::exchange(m_scanWanted, -1);
    if (m_page != Page::CloneScans || !m_list || index >= static_cast<int>(m_scans.size()))
        return;
    Scan &scan = m_scans[static_cast<std::size_t>(index)];
    scan.read = true;
    osc::bambu::Dump dump;
    if (m_hooks.dumps->findScan(scan.uid, &dump) == Dumps::Found::Dump) {
        const Subject subject = subjectOf(dump);
        scan.name = subject.text;
        scan.colorHex = subject.colorHex;
    }
    m_list->renew(); // asks for the next one
}

void Ui::cloneScansScreen()
{
    // Without the collection back to its message
    const bool collection = m_dumps.isRead();
    const Action back = [this, collection] { collection ? open(Page::CloneMaterials) : openCollection(); };
    const std::string title = render(OSC_TR("OsdUi", "Own scans"));
    if (m_scans.empty()) {
        statusBar();
        header(title, collection ? back : Action([this] { open(Page::Start); }));
        emblem(88, Tone::Neutral, LV_SYMBOL_SD_CARD, title);
        lv_obj_t *l = label(m_screen, 16, 236, 288, render(m_scansError), Size::Small, color::Text);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        return;
    }
    const auto fill = [this](int index, List::Row *r) {
        const Scan &scan = m_scans[static_cast<std::size_t>(index)];
        r->name = scan.name.empty() ? scan.uid : scan.name;
        r->dot = true;
        r->colorHex = scan.colorHex;
        if (!scan.name.empty())
            r->detail = scan.uid;
        else if (scan.read)
            r->detail = render(OSC_TR("OsdUi", "not readable"));
        else if (m_scanWanted < 0)
            m_scanWanted = index;
    };
    collectionList(title, dumpCount(m_scans.size()), back, static_cast<int>(m_scans.size()), fill, [this](int index) {
        m_source = {};
        m_source.from = Source::From::Scans;
        loadSource(m_scans[static_cast<std::size_t>(index)].uid);
        open(Page::CloneSource);
    });
}

// false: this file cannot be cloned
bool Ui::loadSource(const std::string &uid)
{
    m_source.uid = uid;
    m_source.dump = {};
    m_source.used = false;
    const Dumps::Found found = m_source.from == Source::From::Scans ? m_hooks.dumps->findScan(uid, &m_source.dump)
                                                                    : m_hooks.dumps->find(uid, &m_source.dump);
    m_source.error = cardError(m_hooks.dumps->state());
    if (!m_source.error.isEmpty())
        return false;
    if (found == Dumps::Found::None)
        m_source.error = OSC_TR("OsdUi", "Dump %1 is missing on the microSD card.").arg(uid);
    else if (found != Dumps::Found::Dump)
        m_source.error = OSC_TR("OsdUi", "Dump %1 on the microSD card cannot be read.").arg(uid);
    else if (osc::Text error; !m_hooks.cloneBambu(m_source.dump)->start(&error))
        m_source.error = error;
    return m_source.error.isEmpty();
}

// Another UID for each clone
void Ui::drawSource()
{
    const Node color = m_dumps.colors()[m_dumpColor];
    const std::string before = m_source.from == Source::From::Collection ? m_source.uid : std::string();
    m_source = {};
    std::uint32_t at = 0;
    for (const char c : m_hooks.random(4))
        at = at << 8 | static_cast<unsigned char>(c);
    for (std::uint32_t i = 0; i < std::min(color.count, MaxDraws); ++i) {
        std::string uid = m_dumps.uid(color.first + (at + i) % color.count);
        if (i == 0 && uid == before)
            uid = m_dumps.uid(color.first + ++at % color.count);
        if (loadSource(uid) || !cardError(m_hooks.dumps->state()).isEmpty())
            return;
    }
}

void Ui::cloneRead(const std::string &uid)
{
    m_session.leave(m_hooks.now());
    m_source = {};
    m_source.from = Source::From::Tag;
    open(Page::CloneSource);
    if (loadSource(uid))
        m_session.begin(m_hooks.cloneBambu(m_source.dump), m_hooks.now(), uid); // the original lies there
}

void Ui::cloneSourceScreen()
{
    const bool collection = m_source.from == Source::From::Collection;
    if (m_source.used && collection)
        drawSource();
    const Action back = [this] {
        if (m_source.from == Source::From::Tag)
            return open(Page::Start);
        if (m_source.from == Source::From::Scans)
            return open(Page::CloneScans);
        if (m_dumps.types()[m_dumpType].count > 1)
            return open(Page::CloneColors);
        open(m_dumps.materials()[m_dumpMaterial].count > 1 ? Page::CloneTypes : Page::CloneMaterials);
    };
    statusBar();
    header(render(OSC_TR("OsdUi", "Clone Bambu")), back);
    const osc::bambu::Dump &dump = m_source.dump;
    if (!m_source.error.isEmpty()) {
        emblem(88, Tone::Warning, LV_SYMBOL_WARNING, render(OSC_TR("OsdUi", "Not possible")));
        lv_obj_t *area = scrollArea(m_screen, 12, 232, 304, 168);
        label(area, 4, 0, 288, render(m_source.error), Size::Small, color::Text);
        actionButton(0, 1, render(OSC_TR("OsdUi", "Try again")), color::Primary, [this] {
            if (m_source.from == Source::From::Collection)
                drawSource();
            else
                loadSource(m_source.uid);
            m_stale = true;
        });
        return;
    }
    const Subject subject = subjectOf(dump);
    // The index knows better names
    std::string name = subject.text, colorName;
    if (collection) {
        name = m_dumps.name(m_dumps.types()[m_dumpType]);
        colorName = m_dumps.name(m_dumps.colors()[m_dumpColor]);
    }
    lv_obj_t *band = box(m_screen, 12, 92, 296, 88, color::Surface, 12);
    lv_obj_t *dot = circle(band, 16, 20, 48, parseColor(subject.colorHex, color::Surface));
    outline(dot, 2, color::Line);
    fitted(band, 80, colorName.empty() ? 31 : 16, 204, name, Size::Medium, Size::Small, color::Text);
    if (!colorName.empty())
        line(band, 80, 46, 204, colorName, Size::Small, color::Muted);

    lv_obj_t *area = scrollArea(m_screen, 12, 192, 304, 128);
    int y = 0;
    const int count = collection ? static_cast<int>(m_dumps.colors()[m_dumpColor].count) : 0;
    fact(area, &y, "Dump",
         count > 1 ? render(OSC_TR("OsdUi", "%1, random of %2").arg(dump.uid).arg(count)) : dump.uid, color::Text);
    fact(area, &y, render(OSC_TR("OsdUi", "Produced")), dateText(dump.productionDate()), color::Text);
    label(m_screen, 16, 332, 288,
          render(OSC_TR("OsdUi", "Needs an empty magic tag: Gen 4, FUID, UFUID or Gen 2 (CUID). It gets the UID of the "
                                 "dump.")),
          Size::Small, color::Muted);
    actionButton(0, 1, render(OSC_TR("OsdUi", "Write clone")), color::Primary,
                 [this] { m_session.begin(m_hooks.cloneBambu(m_source.dump), m_hooks.now()); });
}

} // namespace osd::ui
