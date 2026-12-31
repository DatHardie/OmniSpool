#include "OsdFormat.h"
#include "OsdUi.h"
#include "OsdWidgets.h"

#include "../data/OsdOpenPrintTag.h"

#include <algorithm>
#include <utility>

// Pages for the data to write
namespace osd::ui {

namespace {

using texts::render;

constexpr int FirstRecent = OwnRow - 1; // see m_found
constexpr size_t MaxName = 40;
constexpr int Diameters[] = {175, 285};

std::string notSet()
{
    return render(OSC_TR("OpenSpoolTab", "not set"));
}

std::string orNotSet(const std::string &value, const char *unit)
{
    return value.empty() ? notSet() : value + unit;
}

// Bytes a name may have, 0: any
size_t nameBytes(bool openPrintTag, const char *name)
{
    const osc::opt::Field *f =
        openPrintTag ? openprinttag::shipped().field(osc::opt::Region::Main, name) : nullptr;
    return f ? static_cast<size_t>(f->maxLength) : 0;
}

size_t letters(const std::string &utf8)
{
    return static_cast<size_t>(std::count_if(utf8.begin(), utf8.end(), [](char c) { return (c & 0xC0) != 0x80; }));
}

void eraseLetter(std::string *utf8)
{
    while (!utf8->empty() && (utf8->back() & 0xC0) == 0x80)
        utf8->pop_back();
    if (!utf8->empty())
        utf8->pop_back();
}

} // namespace

// ---- Form

void Ui::dataChanged()
{
    m_message = osc::openspool::validate(m_filament.data).empty() ? osc::openspool::toNdefMessage(m_filament.data)
                                                                  : osc::Bytes();
}

osc::opt::Request Ui::request() const
{
    osc::opt::Request r = openPrintTagRequest(m_filament, m_protection);
    r.newInstanceUuid = randomUuid({}); // for the size, replaced later
    return r;
}

// Names of the form instead of the fields
static std::vector<osc::Text> labelled(std::vector<osc::Text> errors)
{
    const auto own = [](const std::string &field) {
        return field == "material_name" ? OSC_TR("OsdUi", "Color name") : osc::Text();
    };
    for (osc::Text &e : errors)
        e = osc::opt::withLabels(e.withArgs(own));
    return errors;
}

std::vector<osc::Text> Ui::dataErrors(Format format) const
{
    if (format == Format::TigerTag) {
        std::vector<osc::Text> errors;
        const osc::tiger::Data data =
            m_product ? m_product->data : tigerTagData(m_filament, m_hooks.tiger->names(), &errors);
        const std::vector<osc::Text> more = osc::tigertag::inputErrors(data);
        errors.insert(errors.end(), more.begin(), more.end());
        return errors;
    }
    return format == Format::OpenSpool ? osc::openspool::validate(m_filament.data)
                                       : labelled(osc::opt::inputErrors(openprinttag::shipped(), request()));
}

std::vector<osc::Text> Ui::tagReasons(Format format, bool *present) const
{
    if (format == Format::TigerTag)
        return m_session.tigerTagReasons(present);
    return format == Format::OpenSpool ? m_session.openSpoolReasons(m_message, m_protection, present)
                                       : m_session.openPrintTagReasons(request(), present);
}

void Ui::openForm(Format format, Page from)
{
    m_format = format;
    m_formFrom = from;
    if (from != Page::Spool)
        m_formSpool = 0;
    if (from != Page::Tag)
        m_takenFrom.clear();
    m_formY = 0;
    if (format == Format::TigerTag)
        m_hooks.tiger->load(); // the card may be another one
    open(Page::Form);
}

bool Ui::hasFilament() const
{
    return !m_filament.data.brand.empty() || !m_filament.product().empty() || !m_filament.data.colorHex.empty();
}

// Empty brand and product: nothing chosen yet
void Ui::filamentCard(const std::string &colorHex, const std::string &brand, const std::string &product, Action pick)
{
    lv_obj_t *card = box(m_screen, 12, 92, 296, 80, color::Surface, 12);
    lv_obj_t *dot = circle(card, 12, 16, 48, parseColor(colorHex, color::Surface));
    outline(dot, 2, color::Line);
    if (colorHex.empty())
        lv_obj_center(label(dot, 0, 0, 0, "?", Size::Large, color::Muted));
    if (pick) {
        label(card, 272, 27, 0, LV_SYMBOL_RIGHT, Size::Medium, color::Muted);
        tapped(card, std::move(pick));
    }
    if (brand.empty() && product.empty() && colorHex.empty()) {
        line(card, 72, 27, 194, render(OSC_TR("OsdUi", "Choose filament")), Size::Medium, color::Text);
        return;
    }
    line(card, 72, 8, 194, brand, Size::Small, color::Muted);
    line(card, 72, 27, 194, product, Size::Medium, color::Text);
    line(card, 72, 54, 194, colorCode(colorHex), Size::Small, color::Muted);
}

void Ui::formScreen()
{
    if (m_format == Format::TigerTag)
        return tigerForm();
    const osc::openspool::Data &d = m_filament.data;
    const bool openPrintTag = m_format == Format::OpenPrintTag;
    statusBar();
    header(openPrintTag ? "OpenPrintTag" : "OpenSpool", [this] {
        m_protection = osc::TagProtection::None; // never by accident
        open(m_formFrom);
    });
    std::string product = m_filament.product();
    append(&product, d.colorName);
    filamentCard(d.colorHex, d.brand, product, [this] {
        m_chain = true;
        openMakers();
    });
    if (!hasFilament())
        return;
    const bool own = !m_filament.listed;

    m_form = scrollArea(m_screen, 12, 180, 304, linksTo() ? 200 : 224);
    int y = 0;
    const auto value = [&](const std::string &name, const std::string &text, Action action) {
        row(m_form, y, 48, name, text, true, [this, action = std::move(action)] {
            m_chain = false;
            action();
        });
        y += 48;
    };
    if (own)
        value(render(OSC_TR("OsdUi", "Brand")), orNotSet(d.brand, ""),
              [this] { openInput(Page::OwnMaker, m_filament.data.brand, Keys::Layout::Letters); });
    value(render(OSC_TR("OsdUi", "Filament type")), orNotSet(openPrintTag ? m_filament.materialType : d.type, ""),
          [this] { open(Page::Types); });
    // Typical ones are no data of the product
    const bool degrees = !openPrintTag || !m_filament.typicalTemps;
    //: short: a range like 190–230 °C stands beside it
    value(render(OSC_TR("OsdUi", "Nozzle temp.")), orNotSet(degrees ? temperatures(d.minTemp, d.maxTemp) : std::string(), ""), [this] {
        m_minBefore = m_filament.data.minTemp;
        m_maxBefore = m_filament.data.maxTemp;
        open(Page::Temperature);
    });
    value(render(OSC_TR("NtagProtectionBox", "Write protection")),
          //: %1 = name of a password
          m_protection == osc::TagProtection::Password ? render(OSC_TR("OsdUi", "“%1”").arg(m_passwordName))
          : m_protection == osc::TagProtection::Lock   ? render(OSC_TR("OsdUi", "permanent"))
                                                       : render(OSC_TR("OsdUi", "none")),
          [this] { open(Page::Protection); });
    // OpenSpool only has the full weight
    const std::optional<int> left = openPrintTag ? m_filament.left() : std::nullopt;
    value(render(OSC_TR("OsdUi", "Weight")),
          orNotSet(weight(d.weight, left ? std::to_string(*left) : std::string()), ""),
          [this] { open(Page::Weight); });
    value(render(OSC_TR("OsdUi", "Diameter")), orNotSet(decimal(d.diameter), " mm"), [this] { open(Page::Diameter); });
    // Own color or entry without usable code
    if (m_filament.ownCode)
        value(render(OSC_TR("OsdUi", "Color code")), orNotSet(d.colorHex, ""),
              [this] { open(Page::Palette); });
    // Names of the list may be too long
    const size_t most = nameBytes(m_format == Format::OpenPrintTag, "material_name");
    if (own || (most && d.colorName.size() > most))
        value(render(OSC_TR("OsdUi", "Color name")), orNotSet(d.colorName, ""),
              [this] { openInput(Page::ColorName, m_filament.data.colorName, Keys::Layout::Letters); });
    m_fit = label(m_form, 4, y + 10, 288, "", Size::Small, color::Muted);
    updateFit();
    lv_obj_update_layout(m_form);
    lv_obj_scroll_to_y(m_form, m_formY, LV_ANIM_OFF);
    linkLine();
    lv_obj_t *write = button(m_screen, 12, 412, 296, 56,
                             LV_SYMBOL_UPLOAD "  " + render(OSC_TR("OpenSpoolTab", "Write tag")), color::Primary);
    tapped(write, [this] { writeTag(); });
}

// Errors, or what does not fit
void Ui::updateFit()
{
    if (!m_fit)
        return;
    std::string text;
    const auto add = [&text](const std::string &part) { text += (text.empty() ? "" : "\n") + part; };
    for (const osc::Text &error : dataErrors(m_format))
        add(render(error));
    bool warning = !text.empty();
    if (!warning) {
        const bool openPrintTag = m_format == Format::OpenPrintTag, tigerTag = m_format == Format::TigerTag;
        const osc::Text size = tigerTag       ? osc::Text()
                               : openPrintTag ? osc::opt::sizeText(openprinttag::shipped(), request().main)
                                              : osc::openspool::sizeText(m_message);
        if (!size.isEmpty())
            add(render(size));
        const osc::Text noType = OSC_TR("OsdUi", "Without a filament type, the material is not on the tag.");
        const osc::openspool::Data &data = m_filament.data;
        const osc::Text hint = tigerTag                          ? tigerHint()
                               : !openPrintTag                   ? osc::openspool::typeHint(data.type, data.material)
                               : m_filament.materialType.empty() ? noType
                                                                 : osc::Text();
        if (!hint.isEmpty())
            add(render(hint));
        bool present = false;
        std::vector<osc::Text> reasons;
        if (m_takenFrom.empty() || m_session.view().card.uid != m_takenFrom) // another one comes
            reasons = tagReasons(m_format, &present);
        if (!reasons.empty())
            add(render(OSC_TR("OsdUi", "Not for the tag on the reader:")));
        for (const osc::Text &reason : reasons)
            add("• " + render(reason));
        warning = !size.isEmpty() || !hint.isEmpty() || !reasons.empty();
    }
    lv_label_set_text(m_fit, text.c_str());
    lv_obj_set_style_text_color(m_fit, lv_color_hex(warning ? color::Warning : color::Muted), 0);
}

void Ui::writeTag()
{
    if (!dataErrors(m_format).empty())
        return lv_obj_scroll_to_y(m_form, LV_COORD_MAX, LV_ANIM_OFF); // the errors stand there
    m_link = linksTo() ? Link::Wanted : Link::None;
    m_session.spare(m_takenFrom);
    if (m_format == Format::TigerTag)
        m_session.begin(tigerTagMode(tigerData(), tigerSubject(), m_hooks.passwords), m_hooks.now());
    else if (m_format == Format::OpenPrintTag)
        m_session.begin(openPrintTagMode(request(), m_hooks.random, m_hooks.passwords, m_passwordName),
                        m_hooks.now());
    else
        m_session.begin(openSpoolMode(m_filament.data, m_protection, m_hooks.passwords, m_passwordName), m_hooks.now());
}

// ---- Formats to choose from

const char *Ui::formatName(Format format)
{
    return format == Format::OpenPrintTag ? "OpenPrintTag" : format == Format::TigerTag ? "TigerTag" : "OpenSpool";
}

std::vector<Ui::Format> Ui::offeredFormats(bool nfcA, bool nfcV, bool fitsTigerTag) const
{
    std::vector<Format> formats;
    if (nfcA && isOffered(mode::OpenSpool))
        formats.push_back(Format::OpenSpool);
    if (nfcA && m_hooks.tiger && isOffered(mode::TigerTag) && fitsTigerTag)
        formats.push_back(Format::TigerTag);
    if (nfcV && isOffered(mode::OpenPrintTag))
        formats.push_back(Format::OpenPrintTag);
    return formats;
}

void Ui::formatList(const std::vector<Format> &formats, std::function<void(Format)> pick)
{
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    int y = 0;
    for (const Format format : formats) {
        lv_obj_t *r = box(list, 0, y, 296, 55, color::Background);
        line(r, 12, 15, 250, formatName(format), Size::Medium, color::Text);
        label(r, 272, 15, 0, LV_SYMBOL_RIGHT, Size::Medium, color::Muted);
        box(list, 0, y + 55, 296, 1, color::Line);
        tapped(r, [pick, format] { pick(format); });
        y += 56;
    }
}

// ---- Values of a read tag onto another

// Any tag may come next
std::vector<Ui::Format> Ui::newTagFormats() const
{
    return offeredFormats(true, m_session.view().nfcV, true);
}

void Ui::toNewTag(const osc::filamenttag::TagValues &values, const std::string &uid)
{
    m_taken = values;
    m_takenFrom = uid;
    const std::vector<Format> formats = newTagFormats();
    formats.size() == 1 ? fillFromTag(formats.front()) : open(Page::TagFormats);
}

void Ui::tagFormatsScreen()
{
    std::string filament = m_taken.brand;
    append(&filament, m_taken.product());
    statusBar();
    header(render(OSC_TR("OsdUi", "Write")), [this] { open(Page::Tag); }, filament);
    formatList(newTagFormats(), [this](Format format) { fillFromTag(format); });
}

// Always shown before it is written
void Ui::fillFromTag(Format format)
{
    withList(DataKind::OpenSpool, osc::trimmed(m_taken.brand), formatName(format), Page::Tag, [this, format] {
        m_protection = osc::TagProtection::None; // never by accident
        m_filament.pickTag(table(DataKind::OpenSpool), m_taken);
        m_product.reset();
        // A full spool stays the same product
        osc::tigerdb::Product product;
        if (format == Format::TigerTag && m_taken.tigerProduct != osc::tiger::NoProduct && !m_taken.remaining
            && m_hooks.tiger->find(m_taken.tigerBrand, m_taken.tigerProduct, &product))
            m_product = std::move(product);
        dataChanged();
        openForm(format, Page::Tag);
    });
}

// ---- Brand, material, color

const filaments::Table &Ui::table(DataKind kind) const
{
    return m_hooks.lists ? m_hooks.lists->table(kind) : filaments::shipped();
}

void Ui::withList(DataKind kind, const std::string &maker, const std::string &title, Page from, Action then)
{
    // Another table has other rows
    m_maker = m_material = -1;
    m_found.clear();
    if (!m_hooks.lists || m_hooks.lists->prepare(kind, maker))
        return then();
    m_readTitle = title;
    m_readFrom = from;
    m_readThen = std::move(then);
    open(Page::Reading);
}

void Ui::readingScreen()
{
    statusBar();
    header(m_readTitle, [this] { open(m_readFrom); });
    emblem(120, Tone::Neutral, LV_SYMBOL_SD_CARD, render(OSC_TR("OsdUi", "Reading the card ...")));
}

// One piece per turn
void Ui::readList()
{
    m_hooks.lists->tick();
    if (m_hooks.lists->isReady())
        std::exchange(m_readThen, nullptr)();
}

void Ui::openMakers()
{
    withList(listKind(), {}, render(OSC_TR("OsdUi", "Brand")), Page::Form, [this] {
        m_text.clear();
        m_searching = false;
        open(Page::Makers);
    });
}

void Ui::makersScreen()
{
    const auto fill = [this](int index, List::Row *r) {
        const int found = m_found[static_cast<size_t>(index)];
        if (found == OwnRow) {
            r->name = render(OSC_TR("OsdUi", "Other brand ..."));
        } else if (found <= FirstRecent) {
            r->name = m_settings.makers[static_cast<size_t>(FirstRecent - found)];
            r->detail = render(OSC_TR("OsdUi", "last used"));
        } else {
            r->name = table().makers[found].name;
        }
    };
    searchList(render(OSC_TR("OsdUi", "Brand")), {}, [this] { open(Page::Form); }, fill, [this](int found) {
        if (found == OwnRow)
            openInput(Page::OwnMaker, m_text, Keys::Layout::Letters);
        else if (found <= FirstRecent)
            pickMaker(m_settings.makers[static_cast<size_t>(FirstRecent - found)]);
        else
            pickMaker(table().makers[found].name);
    });
}

void Ui::pickMaker(const std::string &name)
{
    withList(listKind(), name, name, Page::Makers, [this, name] {
        const int maker = filaments::findMaker(table(), name);
        if (filaments::materials(table(), maker).count > 0)
            return openMaterials(maker);
        m_ownMaker = name;
        open(Page::Types);
    });
}

void Ui::openMaterials(int maker)
{
    m_maker = maker;
    m_ownMaker = table().makers[maker].name;
    const filaments::Range range = filaments::materials(table(), maker);
    if (range.count == 1)
        openColors(range.first);
    else
        open(Page::Materials);
}

void Ui::materialsScreen()
{
    const filaments::Range range = filaments::materials(table(), m_maker);
    statusBar();
    header(render(OSC_TR("OsdUi", "Material")), [this] { openMakers(); }, m_ownMaker);
    const auto fill = [this, range](int index, List::Row *r) {
        r->name = table().materials[range.first + index].name;
    };
    m_list = std::make_unique<List>(m_screen, 92, 388, fill, [this, range](int index) {
        m_pending = [this, material = range.first + index] { openColors(material); };
    });
    m_list->setCount(range.count, 0);
}

void Ui::openColors(int material)
{
    m_material = material;
    m_ownMaterial = table().materials[material].name;
    m_text.clear();
    m_searching = false;
    open(Page::Colors);
}

void Ui::colorsScreen()
{
    const auto fill = [this](int index, List::Row *r) {
        const int found = m_found[static_cast<size_t>(index)];
        if (found == OwnRow) {
            r->name = render(OSC_TR("OsdUi", "Other color ..."));
            return;
        }
        const filaments::Color &c = table().colors[found];
        const std::string code = filaments::hex(c);
        r->name = c.name;
        r->detail = code.empty() ? std::string() : "#" + code;
        r->dot = true;
        r->colorHex = c.digits == 6 ? code : std::string();
        if (const filaments::Values *v = filaments::values(table(), found))
            append(&r->detail, temperatures(v->minTemp, v->maxTemp));
    };
    const bool several = filaments::materials(table(), m_maker).count > 1;
    searchList(render(OSC_TR("OsdUi", "Color")), m_ownMaker + " · " + m_ownMaterial,
               [this, several] { several ? open(Page::Materials) : openMakers(); }, fill, [this](int found) {
                   if (found == OwnRow) {
                       open(Page::Palette);
                       return;
                   }
                   m_filament.pickColor(table(), m_maker, m_material, found);
                   picked();
               });
}

// The end of the chain
void Ui::picked()
{
    std::vector<std::string> &makers = m_settings.makers;
    const std::string &brand = m_filament.data.brand;
    if (makers.empty() || makers.front() != brand) {
        makers.erase(std::remove(makers.begin(), makers.end(), brand), makers.end());
        makers.insert(makers.begin(), brand);
        makers.resize(std::min(makers.size(), MaxMakers));
        m_hooks.setMakers(makers);
    }
    m_product.reset();
    m_formSpool = 0; // another filament
    m_taken = {};
    dataChanged();
    m_formY = 0;
    open(Page::Form);
}

void Ui::searchList(const std::string &title, const std::string &subtitle, Action back, List::Fill fill,
                    std::function<void(int)> pick)
{
    const auto taps = [this, pick = std::move(pick)](int index) {
        m_pending = [pick, found = m_found[static_cast<size_t>(index)]] { pick(found); };
    };
    statusBar();
    if (m_searching) {
        // Field and list above the keys
        field(34, 296, render(OSC_TR("OsdUi", "Search")), {});
        m_list = std::make_unique<List>(m_screen, 88, 148, std::move(fill), taps);
        keys(MaxName, [] { return true; }, [this] {
            m_searching = false;
            m_stale = true;
        });
    } else {
        header(title, std::move(back), subtitle);
        field(92, 296, render(OSC_TR("OsdUi", "Search")), [this] {
            m_searching = true;
            m_layout = Keys::Layout::Letters;
            m_stale = true;
        });
        const int y = m_page == Page::Spools ? 196 : 148; // spoolButtons() are above
        m_list = std::make_unique<List>(m_screen, y, 480 - y, std::move(fill), taps);
    }
    search();
}

void Ui::search(bool keepPlace)
{
    m_found.clear();
    std::vector<std::uint16_t> found;
    if (m_page == Page::Makers) {
        found = filaments::searchMakers(table(), m_text);
        for (size_t i = 0; m_text.empty() && i < m_settings.makers.size(); ++i)
            m_found.push_back(FirstRecent - static_cast<int>(i));
    } else if (m_page == Page::Spools) {
        m_found = osc::spoolman::searchSpools(m_hooks.spoolman->view().spools, m_text, m_withoutTag);
        if (m_found.empty())
            m_found.push_back(NothingRow);
    } else if (m_page == Page::OtherFilaments) {
        m_found = osc::spoolman::searchFilaments(m_hooks.spoolman->view().offer.filaments, m_text);
        if (m_found.empty())
            m_found.push_back(NothingRow);
    } else if (m_page == Page::TigerBrands || m_page == Page::TigerProducts) {
        m_found = searchTiger();
    } else {
        found = filaments::searchColors(table(), filaments::colors(table(), m_material), m_text);
    }
    m_found.insert(m_found.end(), found.begin(), found.end());
    if (m_page != Page::OtherFilaments)
        m_found.push_back(OwnRow);
    const int top = keepPlace ? m_list->scrollY() : m_page == Page::Spools ? std::exchange(m_spoolsTop, 0) : 0;
    m_list->setCount(static_cast<int>(m_found.size()), top);
}

// ---- Own brand or color

void Ui::ownMakerScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Brand")), [this] { m_chain ? openMakers() : open(Page::Form); });
    field(92, 296, render(OSC_TR("OsdUi", "Name")), {});
    keys(MaxName, [this] { return !osc::trimmed(m_text).empty(); }, [this] {
        if (m_chain)
            return pickMaker(osc::trimmed(m_text));
        m_filament.data.brand = osc::trimmed(m_text);
        dataChanged();
        open(Page::Form);
    }, nameBytes(m_format == Format::OpenPrintTag, "brand_name"));
}

void Ui::typesScreen()
{
    const bool openPrintTag = m_format == Format::OpenPrintTag;
    std::vector<std::string> types;
    if (!openPrintTag)
        types = osc::openspool::filamentTypes();
    else if (!m_chain)
        types.emplace_back(); // not set
    for (const osc::opt::Item &item : openprinttag::shipped().items("material_type")) {
        if (openPrintTag)
            types.push_back(item.name);
    }
    const std::string current = openPrintTag ? m_filament.materialType : m_filament.data.type;
    statusBar();
    header(render(OSC_TR("OsdUi", "Filament type")), [this] { m_chain ? openMakers() : open(Page::Form); },
           m_chain ? m_ownMaker : std::string());
    const auto fill = [types, current, chain = m_chain](int index, List::Row *r) {
        const std::string &type = types[static_cast<size_t>(index)];
        r->name = orNotSet(type, "");
        r->selected = !chain && type == current;
    };
    m_list = std::make_unique<List>(m_screen, 92, 388, fill, [this, types, openPrintTag](int index) {
        m_pending = [this, openPrintTag, type = types[static_cast<size_t>(index)]] {
            if (m_chain) {
                m_ownMaterial = type;
                open(Page::Palette);
                return;
            }
            // Same type: own temperatures stay
            if (openPrintTag && type != m_filament.materialType)
                m_filament.pickMaterialType(type);
            else if (!openPrintTag && type != m_filament.data.type)
                m_filament.pickType(type);
            dataChanged();
            open(Page::Form);
        };
    });
    const auto at = std::find(types.begin(), types.end(), current);
    // The current one in the middle
    m_list->setCount(static_cast<int>(types.size()), m_chain || at == types.end()
                                                         ? 0
                                                         : (static_cast<int>(at - types.begin()) - 3) * List::RowHeight);
}

// Common colors, others by their code
void Ui::paletteScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Color")), [this] {
        if (!m_chain)
            open(Page::Form);
        else if (m_maker < 0)
            open(Page::Types);
        else
            openColors(m_material);
    });
    const std::pair<const char *, osc::Text> shades[] = {
        {"000000", OSC_TR("OsdUi", "Black")},  {"FFFFFF", OSC_TR("OsdUi", "White")},
        {"808080", OSC_TR("OsdUi", "Grey")},   {"C0C0C0", OSC_TR("OsdUi", "Silver")},
        {"D32F2F", OSC_TR("OsdUi", "Red")},    {"F57C00", OSC_TR("OsdUi", "Orange")},
        {"FBC02D", OSC_TR("OsdUi", "Yellow")}, {"388E3C", OSC_TR("OsdUi", "Green")},
        {"1976D2", OSC_TR("OsdUi", "Blue")},   {"7B1FA2", OSC_TR("OsdUi", "Purple")},
        {"E91E63", OSC_TR("OsdUi", "Pink")},   {"6D4C41", OSC_TR("OsdUi", "Brown")}};
    const std::string current = m_chain ? std::string() : m_filament.data.colorHex;
    int index = 0;
    for (const auto &[hex, name] : shades) {
        const bool selected = current == hex;
        lv_obj_t *cell = box(m_screen, 12 + index % 4 * 76, 88 + index / 4 * 100, 76, 96, color::Background, 10);
        lv_obj_t *dot = circle(cell, 10, 8, 56, parseColor(hex, color::Background));
        outline(dot, 2, selected ? color::PrimaryLight : color::Line);
        lv_obj_t *l = line(cell, 0, 68, 76, render(name), Size::Small, selected ? color::Text : color::Muted);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        tapped(cell, [this, code = std::string(hex)] { pickHex(code); });
        ++index;
    }
    actionButton(0, 1, render(OSC_TR("OsdUi", "Other color (hex code)")), color::Raised, [this] {
        openInput(Page::Hex, m_chain ? std::string() : m_filament.data.colorHex, Keys::Layout::Hex);
    });
}

void Ui::hexScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Color code")), [this] { open(Page::Palette); });
    m_swatch = circle(m_screen, 252, 88, 56, color::Background);
    outline(m_swatch, 2, color::Line);
    field(92, 228, "RRGGBB", {});
    keys(6, [this] { return m_text.size() == 6; }, [this] { pickHex(m_text); });
}

void Ui::pickHex(const std::string &hex)
{
    if (m_chain) {
        m_filament.pickOwn(m_ownMaker, m_ownMaterial, hex, {});
        picked();
        return;
    }
    m_filament.data.colorHex = hex;
    dataChanged();
    open(Page::Form);
}

void Ui::colorNameScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Color name")), [this] { open(Page::Form); });
    field(92, 296, render(OSC_TR("OsdUi", "Name")), {});
    keys(MaxName, [] { return true; }, [this] {
        m_filament.data.colorName = osc::trimmed(m_text);
        dataChanged();
        open(Page::Form);
    }, nameBytes(m_format == Format::OpenPrintTag, "material_name"));
}

// ---- Values

void Ui::temperatureScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Nozzle temp.")), [this] {
        m_filament.data.minTemp = m_minBefore;
        m_filament.data.maxTemp = m_maxBefore;
        dataChanged();
        open(Page::Form);
    });
    stepper(108, render(OSC_TR("OsdUi", "from")), true);
    stepper(228, render(OSC_TR("OsdUi", "to")), false);
    showTemperatures();
    actionButton(0, 1, "OK", color::Primary, [this] {
        m_filament.typicalTemps = false; // taken over
        dataChanged();
        open(Page::Form);
    });
}

// Steps of 5; both ends stay in order
void Ui::stepper(int y, const std::string &name, bool lower)
{
    line(m_screen, 16, y, 288, name, Size::Medium, color::Muted);
    m_temperatures[lower ? 0 : 1] = centered(m_screen, y + 40, "", Size::Large, color::Text);
    for (const int step : {-5, 5}) {
        lv_obj_t *b = button(m_screen, step < 0 ? 12 : 252, y + 28, 56, 56, step < 0 ? LV_SYMBOL_MINUS : LV_SYMBOL_PLUS,
                             color::Raised);
        m_actions.push_back([this, step, lower] {
            if (tooEarly())
                return;
            osc::openspool::Data &d = m_filament.data;
            int &value = lower ? d.minTemp : d.maxTemp;
            if (value <= 0 && !osc::openspool::defaultTemperatures(d.type, &d.minTemp, &d.maxTemp))
                d.minTemp = d.maxTemp = 200;
            else
                value = step > 0 ? (value / 5 + 1) * 5 : ((value + 4) / 5 - 1) * 5;
            value = std::clamp(value, 5, osc::openspool::MaxTemp);
            if (d.minTemp > d.maxTemp)
                (lower ? d.maxTemp : d.minTemp) = value;
            dataChanged();
            showTemperatures();
        });
        const auto event = [](lv_event_t *e) { (*static_cast<Action *>(lv_event_get_user_data(e)))(); };
        lv_obj_set_clickable(b, true);
        lv_obj_set_style_bg_color(b, lv_color_hex(color::Line), LV_STATE_PRESSED);
        lv_obj_add_event_cb(b, event, LV_EVENT_SHORT_CLICKED, &m_actions.back());
        lv_obj_add_event_cb(b, event, LV_EVENT_LONG_PRESSED_REPEAT, &m_actions.back());
    }
}

void Ui::showTemperatures()
{
    const osc::openspool::Data &d = m_filament.data;
    lv_label_set_text(m_temperatures[0], orNotSet(temperatures(d.minTemp, d.minTemp), "").c_str());
    lv_label_set_text(m_temperatures[1], orNotSet(temperatures(d.maxTemp, d.maxTemp), "").c_str());
}

void Ui::weightScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Weight")), [this] { open(Page::Form); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    std::vector<std::string> weights;
    for (const std::uint16_t w : m_filament.values.weights) {
        if (w > 0)
            weights.push_back(std::to_string(w));
    }
    const std::string current = m_filament.data.weight;
    if (!current.empty() && std::find(weights.begin(), weights.end(), current) == weights.end())
        weights.push_back(current);
    weights.emplace_back(); // not set
    int index = 0;
    for (const std::string &weight : weights) {
        choice(list, index++, orNotSet(weight, " g"), weight == current, [this, weight] {
            m_filament.pickWeight(weight);
            dataChanged();
            open(Page::Form);
        });
    }
    choice(list, index, render(OSC_TR("OsdUi", "Other weight ...")), false,
           [this] { openInput(Page::OwnWeight, {}, Keys::Layout::Number); });
}

void Ui::ownWeightScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Weight")), [this] { open(Page::Weight); });
    field(92, 296, render(OSC_TR("OsdUi", "Grams without the spool")), {});
    keys(5, [this] { return m_text.find_first_not_of('0') != std::string::npos; }, [this] {
        m_filament.pickWeight(m_text.substr(m_text.find_first_not_of('0')));
        dataChanged();
        open(Page::Form);
    });
}

void Ui::diameterScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Diameter")), [this] { open(Page::Form); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    std::vector<std::string> diameters;
    for (const int d : Diameters)
        diameters.push_back(diameterText(d));
    const std::string current = m_filament.data.diameter;
    const bool two = m_format == Format::TigerTag; // it knows no others
    if (!two && !current.empty() && std::find(diameters.begin(), diameters.end(), current) == diameters.end())
        diameters.push_back(current);
    if (!two)
        diameters.emplace_back(); // not set
    int index = 0;
    for (const std::string &diameter : diameters) {
        choice(list, index++, orNotSet(decimal(diameter), " mm"), diameter == current, [this, diameter] {
            m_filament.data.diameter = diameter;
            dataChanged();
            open(Page::Form);
        });
    }
}

void Ui::protectionScreen()
{
    statusBar();
    header(render(OSC_TR("NtagProtectionBox", "Write protection")), [this] { open(Page::Form); });
    const std::pair<osc::TagProtection, osc::Text> choices[] = {
        {osc::TagProtection::None, OSC_TR("NtagProtectionBox", "None")},
        {osc::TagProtection::Password,
         OSC_TR("NtagProtectionBox", "Password (reversible)")},
        {osc::TagProtection::Lock, OSC_TR("NtagProtectionBox", "Lock permanently (can never be changed again)")}};
    int y = 92;
    for (const auto &[protection, text] : choices) {
        const osc::TagProtection p = protection;
        if (p == osc::TagProtection::Password && !m_hooks.passwords)
            continue;
        const bool lock = p == osc::TagProtection::Lock;
        lv_obj_t *r = box(m_screen, 12, y, 296, 72, color::Surface, 12);
        lv_obj_t *l = label(r, 16, 0, 228, render(text), Size::Medium, lock ? color::DangerLight : color::Text);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 16, 0);
        if (m_protection == p)
            lv_obj_align(label(r, 0, 0, 0, LV_SYMBOL_OK, Size::Medium, color::PrimaryLight), LV_ALIGN_RIGHT_MID, -14, 0);
        tapped(r, [this, p] {
            if (p == osc::TagProtection::Password)
                return openPasswordChoice();
            m_protection = p;
            open(Page::Form);
        });
        y += 84;
    }
}

// ---- Input

void Ui::openInput(Page page, std::string text, Keys::Layout layout)
{
    m_text = std::move(text);
    m_layout = layout;
    m_searching = false;
    open(page);
}

void Ui::field(int y, int width, const std::string &hint, Action action)
{
    lv_obj_t *f = box(m_screen, 12, y, width, 48, color::Raised, 10);
    m_hint = hint;
    m_field = label(f, 14, 11, 0, "", Size::Medium, color::Text);
    if (action) {
        tapped(f, std::move(action));
    } else {
        outline(f, 2, color::PrimaryLight);
        m_cursor = box(f, 14, 11, 2, 26, color::Text);
    }
    updateField();
}

bool Ui::isPassword() const
{
    return m_page == Page::WifiPassword || m_page == Page::SpoolmanPassword || m_page == Page::PasswordImport
        || m_page == Page::PasswordExport || m_page == Page::PasswordRepeat;
}

// With an eye that shows the letters
void Ui::passwordField(int y)
{
    field(y, 240, render(OSC_TR("OsdUi", "Password")), {});
    lv_obj_t *eye = box(m_screen, 260, y, 48, 48, color::Raised, 10);
    lv_obj_t *icon = label(eye, 0, 0, 0, m_visible ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN, Size::Medium, color::Text);
    lv_obj_center(icon);
    // In place: the keys keep their state
    m_actions.push_back([this, icon] {
        if (tooEarly())
            return;
        m_visible = !m_visible;
        lv_label_set_text(icon, m_visible ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN);
        updateField();
    });
    onClick(
        eye, [](lv_event_t *e) { (*static_cast<Action *>(lv_event_get_user_data(e)))(); }, &m_actions.back());
}

void Ui::updateField()
{
    const bool hint = m_text.empty();
    std::string text = hint ? m_hint : std::string();
    if (isPassword() && !m_visible) {
        for (size_t i = 0; i < m_text.size(); ++i)
            text += "•";
    } else if (!hint) {
        text = m_page == Page::Hex ? "#" + m_text : m_text;
    }
    lv_label_set_text(m_field, text.c_str());
    lv_obj_set_style_text_color(m_field, lv_color_hex(hint ? color::Muted : color::Text), 0);
    lv_obj_update_layout(m_field);
    // The end stays visible
    const int width = lv_obj_get_width(m_field), space = lv_obj_get_width(lv_obj_get_parent(m_field)) - 28;
    const int x = std::min(12, space + 12 - width);
    lv_obj_set_x(m_field, x);
    if (m_cursor)
        lv_obj_set_x(m_cursor, hint ? 10 : x + width + 1);
    if (m_unit) {
        lv_obj_set_x(m_unit, x + width + 8);
        lv_obj_set_hidden(m_unit, hint);
    }
    if (m_swatch)
        lv_obj_set_style_bg_color(m_swatch, lv_color_hex(parseColor(m_text, color::Background)), 0);
}

void Ui::keys(size_t maxLetters, std::function<bool()> valid, Action done, size_t maxBytes)
{
    m_valid = std::move(valid);
    Keys::Events events;
    // The tap that opened the page types nothing
    events.typed = [this, maxLetters, maxBytes](const std::string &text) {
        if (tooEarly())
            return;
        m_keys->setShift(false);
        if (letters(m_text) >= maxLetters || (maxBytes > 0 && m_text.size() + text.size() > maxBytes))
            return;
        m_text += text;
        m_changed = true;
    };
    events.erase = [this] {
        if (tooEarly())
            return;
        eraseLetter(&m_text);
        m_changed = true;
    };
    events.ok = [this, done = std::move(done)] { m_pending = done; };
    events.layout = [this](Keys::Layout layout) {
        m_layout = layout;
        m_pending = [this] { m_stale = true; };
    };
    const bool ascii = isPassword() || m_page == Page::SpoolmanServer || m_page == Page::SpoolmanUser;
    const bool exact = ascii || m_page == Page::WifiName;
    m_keys = std::make_unique<Keys>(m_screen, m_layout, ascii, std::move(events));
    m_keys->setOk(m_valid());
    // Names start with a capital
    m_keys->setShift(m_layout == Keys::Layout::Letters && m_text.empty() && !m_searching && !exact);
}

void Ui::inputChanged()
{
    m_changed = false;
    updateField();
    m_keys->setOk(m_valid());
    if (m_list)
        search();
    if (m_net)
        showNet();
}

} // namespace osd::ui
