#include "OsdUi.h"

#include "OsdFormat.h"
#include "OsdWidgets.h"

#include <algorithm>
#include <utility>

// TigerTag: products of the card or own values
namespace osd::ui {

namespace {

using texts::render;

std::string notSet()
{
    return render(OSC_TR("OpenSpoolTab", "not set"));
}

std::string hexOf(const osc::tiger::Rgb &color)
{
    return osc::toHex(osc::Bytes(color.begin(), color.end()));
}

osc::Text ownValues()
{
    return OSC_TR("OsdUi", "Own values ...");
}

// ASCII only, enough to sort
int compare(const char *a, const char *b)
{
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : static_cast<unsigned char>(c); };
    for (; *a && lower(*a) == lower(*b); ++a, ++b) {
    }
    return lower(*a) - lower(*b);
}

// Before the time; an incomplete index has none
std::string dateOf(const osc::tigerdb::Tables &tables)
{
    return tables.date == osc::tigerdb::PartialDate ? render(OSC_TR("OsdUi", "incomplete")) : tables.date.substr(0, 10);
}

} // namespace

osc::tiger::Data Ui::tigerData() const
{
    return m_product ? m_product->data : tigerTagData(m_filament, m_table, m_hooks.tiger->names());
}

// The chosen TigerTag material, else the filament's
std::string Ui::tigerMaterialName() const
{
    const osc::tigerdb::Material *m = m_hooks.tiger->names().material(m_filament.tigerMaterial);
    return m ? m->name : m_filament.product();
}

Subject Ui::tigerSubject() const
{
    const osc::tiger::Data d = tigerData();
    if (!m_product) {
        std::string text = m_filament.data.brand;
        text += (text.empty() ? "" : " ") + tigerMaterialName();
        append(&text, m_filament.data.colorName);
        return {std::move(text), hexOf(d.color)};
    }
    const osc::tigerdb::Brand *brand = m_hooks.tiger->names().brand(d.brand);
    std::string text = brand ? brand->name + " " : std::string();
    text += m_product->series;
    append(&text, m_product->name);
    return {std::move(text), hexOf(d.color)};
}

osc::Text Ui::tigerHint() const
{
    const std::string &brand = m_filament.data.brand;
    if (m_product || brand.empty() || osc::equalNoCase(brand, osc::tiger::GenericName) || tigerData().brand != osc::tiger::GenericBrand)
        return {};
    //: %1 = name TigerTag has for it
    return OSC_TR("OsdUi", "TigerTag does not know this brand. Tag readers show \"%1\".")
        .arg(osc::tiger::GenericName);
}

std::string Ui::tigerSetting() const
{
    return m_hooks.tiger->hasProducts() ? dateOf(m_hooks.tiger->card()) : render(OSC_TR("OsdUi", "not loaded"));
}

void Ui::openTigerUpdate(Page from)
{
    m_productsFrom = from;
    m_hooks.tiger->load(); // the card may be another one
    open(Page::TigerUpdate);
}

void Ui::tigerForm()
{
    const osc::tigerdb::Tables &names = m_hooks.tiger->names();
    const osc::openspool::Data &d = m_filament.data;
    const osc::tiger::Data t = tigerData();
    statusBar();
    header("TigerTag", [this] { open(m_formFrom); });
    std::string brand = d.brand, product = tigerMaterialName(), hex = d.colorHex;
    append(&product, d.colorName);
    if (m_product) {
        const osc::tigerdb::Brand *known = names.brand(t.brand);
        brand = known ? known->name : std::string();
        product = m_product->series;
        append(&product, m_product->name);
        hex = hexOf(t.color);
    }
    filamentCard(hex, brand, product, [this] { m_hooks.tiger->hasProducts() ? openTigerBrands() : openTigerOwn(); });
    const bool chosen = m_product || hasFilament();
    m_form = scrollArea(m_screen, 12, 180, 304, chosen ? 224 : 292);
    int y = 0;
    const auto add = [&](const std::string &name, const std::string &text, Action action) {
        const bool more = static_cast<bool>(action);
        Action edit = more ? Action([this, action = std::move(action)] {
            m_chain = false;
            action();
        })
                           : Action();
        row(m_form, y, 48, name, text.empty() ? notSet() : text, more, std::move(edit));
        y += 48;
    };
    // A product's number stands for all its values
    const auto value = [&](const osc::Text &name, const std::string &text, Action action) {
        if (m_product && text.empty())
            return;
        add(render(name), text, m_product ? Action() : std::move(action));
    };
    if (chosen) {
        const osc::tigerdb::Material *material = names.material(t.material);
        const osc::tigerdb::Aspect *finish = names.aspect(t.aspect1);
        const bool own = !m_product && m_filament.color < 0;
        if (own)
            value(OSC_TR("OsdUi", "Brand"), d.brand,
                  [this] { openInput(Page::OwnMaker, m_filament.data.brand, Keys::Layout::Letters); });
        value(OSC_TR("OsdUi", "Material"), material ? material->name : std::string(), [this] { open(Page::TigerMaterials); });
        value(OSC_TR("OsdUi", "Finish"), finish && osc::tigerdb::offered(*finish) ? finish->name : std::string(),
              [this] { open(Page::TigerFinishes); });
        value(OSC_TR("OsdUi", "Nozzle temp."), temperatures(t.nozzleMin, t.nozzleMax), [this, t] {
            m_minBefore = m_filament.data.minTemp;
            m_maxBefore = m_filament.data.maxTemp;
            m_filament.data.minTemp = t.nozzleMin;
            m_filament.data.maxTemp = t.nozzleMax;
            open(Page::Temperature);
        });
        const std::uint32_t grams = osc::tiger::grams(t);
        value(OSC_TR("OsdUi", "Weight"), grams ? std::to_string(grams) + " g" : std::string(), [this] { open(Page::Weight); });
        const std::string mm = osc::tiger::diameterMm(t.diameter);
        value(OSC_TR("OsdUi", "Diameter"), mm.empty() ? std::string() : decimal(mm) + " mm",
              [this] { open(Page::Diameter); });
        if (own || (!m_product && m_table.colors[m_filament.color].digits != 6))
            value(OSC_TR("OsdUi", "Color code"), d.colorHex,
                  [this] { open(Page::Palette); });
    }
    if (!m_hooks.tiger->hasProducts())
        add(render(OSC_TR("OsdUi", "Products")), tigerSetting(), [this] { openTigerUpdate(Page::Form); });
    if (!chosen)
        return;
    m_fit = label(m_form, 4, y + 10, 288, "", Size::Small, color::Muted);
    updateFit();
    lv_obj_update_layout(m_form);
    lv_obj_scroll_to_y(m_form, m_formY, LV_ANIM_OFF);
    lv_obj_t *write = button(m_screen, 12, 412, 296, 56,
                             LV_SYMBOL_UPLOAD "  " + render(OSC_TR("OpenSpoolTab", "Write tag")), color::Primary);
    tapped(write, [this] { writeTag(); });
}

// The filament list of the other formats
void Ui::openTigerOwn()
{
    m_chain = true;
    openMakers();
}

// ---- Products of the card

void Ui::openTigerBrands()
{
    const osc::tigerdb::Tables &card = m_hooks.tiger->card();
    m_tigerBrands.clear();
    for (const osc::tigerdb::BrandFile &file : card.files) {
        const osc::tigerdb::Brand *brand = card.brand(file.brand);
        if (brand && brand->filament && file.products > 0)
            m_tigerBrands.push_back(*brand);
    }
    std::sort(m_tigerBrands.begin(), m_tigerBrands.end(), [](const osc::tigerdb::Brand &a, const osc::tigerdb::Brand &b) {
        return filaments::fold(a.name) < filaments::fold(b.name);
    });
    m_text.clear();
    m_searching = false;
    open(Page::TigerBrands);
}

std::vector<int> Ui::searchTiger() const
{
    const std::string wanted = filaments::fold(osc::trimmed(m_text));
    std::vector<int> found;
    const auto add = [&](std::size_t index, const std::string &text) {
        if (wanted.empty() || filaments::fold(text).find(wanted) != std::string::npos)
            found.push_back(static_cast<int>(index));
    };
    for (std::size_t i = 0; m_page == Page::TigerBrands && i < m_tigerBrands.size(); ++i)
        add(i, m_tigerBrands[i].name);
    for (std::size_t i = 0; m_page == Page::TigerProducts && i < m_tigerProducts.size(); ++i) {
        const char *const names = m_tigerNames.c_str();
        add(i, std::string(names + m_tigerProducts[i].detail) + ' ' + (names + m_tigerProducts[i].name));
    }
    return found;
}

void Ui::tigerBrandsScreen()
{
    const auto fill = [this](int index, List::Row *r) {
        const int found = m_found[static_cast<std::size_t>(index)];
        r->name = found == OwnRow ? render(ownValues()) : m_tigerBrands[static_cast<std::size_t>(found)].name;
    };
    searchList(render(OSC_TR("OsdUi", "Brand")), "TigerTag", [this] { open(Page::Form); }, fill, [this](int found) {
        found == OwnRow ? openTigerOwn() : openTigerProducts(m_tigerBrands[static_cast<std::size_t>(found)].id);
    });
}

void Ui::openTigerProducts(std::uint16_t brand)
{
    m_tigerBrand = brand;
    m_tigerProducts.clear();
    m_tigerNames.clear();
    m_text.clear();
    m_searching = false;
    m_loading = true; // up to 330 KB
    open(Page::TigerProducts);
}

void Ui::loadTigerProducts()
{
    m_loading = false;
    m_stale = true;
    std::string series;
    std::uint32_t weight = 0, detail = 0;
    std::uint8_t diameter = 0;
    const auto keep = [this](const std::string &text) {
        const auto at = static_cast<std::uint32_t>(m_tigerNames.size());
        m_tigerNames.append(text).push_back('\0');
        return at;
    };
    m_hooks.tiger->each(m_tigerBrand, [&](const osc::tigerdb::Product &p) {
        const std::uint32_t grams = osc::tiger::grams(p.data);
        if (m_tigerProducts.empty() || p.series != series || grams != weight || p.data.diameter != diameter) {
            series = p.series;
            weight = grams;
            diameter = p.data.diameter;
            std::string text = series;
            append(&text, grams ? std::to_string(grams) + " g" : std::string());
            append(&text, diameter == osc::tiger::Diameter285 ? decimal(osc::tiger::diameterMm(diameter)) + " mm" : std::string());
            detail = keep(text);
        }
        TigerProduct row;
        row.id = p.id;
        row.name = keep(p.name);
        row.detail = detail;
        row.sku = keep(p.sku);
        row.color = p.data.color;
        m_tigerProducts.push_back(row);
        return true;
    });
    const char *const names = m_tigerNames.c_str();
    std::sort(m_tigerProducts.begin(), m_tigerProducts.end(), [names](const TigerProduct &a, const TigerProduct &b) {
        const int order = a.detail == b.detail ? 0 : compare(names + a.detail, names + b.detail);
        return order != 0 ? order < 0 : compare(names + a.name, names + b.name) < 0;
    });
    for (std::size_t i = 1; i < m_tigerProducts.size(); ++i) {
        TigerProduct &a = m_tigerProducts[i - 1], &b = m_tigerProducts[i];
        if (compare(names + a.detail, names + b.detail) == 0 && compare(names + a.name, names + b.name) == 0)
            a.twin = b.twin = true;
    }
}

void Ui::tigerProductsScreen()
{
    const osc::tigerdb::Brand *brand = m_hooks.tiger->card().brand(m_tigerBrand);
    const std::string title = render(OSC_TR("OsdUi", "Product")), name = brand ? brand->name : std::string();
    const Action back = [this] { openTigerBrands(); };
    if (m_loading || m_tigerProducts.empty()) {
        statusBar();
        header(title, back, name);
        if (m_loading)
            return emblem(120, Tone::Neutral, LV_SYMBOL_SD_CARD, render(OSC_TR("OsdUi", "Reading the card ...")));
        emblem(88, Tone::Warning, LV_SYMBOL_WARNING, render(OSC_TR("OsdUi", "Not possible")));
        const osc::Text noCard = cardError(m_hooks.tiger->state());
        label(m_screen, 16, 236, 288,
              render(noCard.isEmpty() ? OSC_TR("OsdUi", "The products on the microSD card cannot be read.") : noCard),
              Size::Small, color::Text);
        return;
    }
    const auto fill = [this](int index, List::Row *r) {
        const int found = m_found[static_cast<std::size_t>(index)];
        if (found == OwnRow) {
            r->name = render(ownValues());
            return;
        }
        const TigerProduct &p = m_tigerProducts[static_cast<std::size_t>(found)];
        r->name = m_tigerNames.c_str() + p.name;
        r->detail = p.twin ? m_tigerNames.c_str() + p.sku : std::string();
        append(&r->detail, m_tigerNames.c_str() + p.detail);
        r->dot = true;
        r->colorHex = hexOf(p.color);
    };
    searchList(title, name, back, fill, [this](int found) {
        if (found == OwnRow)
            return openTigerOwn();
        osc::tigerdb::Product product;
        if (!m_hooks.tiger->find(m_tigerBrand, m_tigerProducts[static_cast<std::size_t>(found)].id, &product)) {
            m_tigerProducts.clear(); // the card is gone
            m_stale = true;
            return;
        }
        m_product = std::move(product);
        m_formY = 0;
        open(Page::Form);
    });
}

// ---- Own values

void Ui::tigerMaterialsScreen()
{
    std::vector<std::pair<std::string, std::uint16_t>> entries;
    for (const osc::tigerdb::Material &m : m_hooks.tiger->names().materials) {
        if (osc::tigerdb::offered(m))
            entries.emplace_back(m.name, m.id);
    }
    std::sort(entries.begin(), entries.end());
    const std::uint16_t current = tigerData().material;
    statusBar();
    header(render(OSC_TR("OsdUi", "Material")), [this] { open(Page::Form); });
    const auto fill = [entries, current](int index, List::Row *r) {
        const auto &[name, id] = entries[static_cast<std::size_t>(index)];
        r->name = name;
        r->selected = id == current;
    };
    m_list = std::make_unique<List>(m_screen, 92, 388, fill, [this, current, entries](int index) {
        m_pending = [this, current, id = entries[static_cast<std::size_t>(index)].second] {
            if (id != current)
                m_filament.tigerMaterial = id;
            open(Page::Form);
        };
    });
    const auto at = std::find_if(entries.begin(), entries.end(), [current](const auto &e) { return e.second == current; });
    // The current one in the middle
    m_list->setCount(static_cast<int>(entries.size()),
                     at == entries.end() ? 0 : (static_cast<int>(at - entries.begin()) - 3) * List::RowHeight);
}

// Those of one color: no more fit here
void Ui::tigerFinishesScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Finish")), [this] { open(Page::Form); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    std::vector<osc::tigerdb::Aspect> finishes;
    for (const osc::tigerdb::Aspect &a : m_hooks.tiger->names().aspects) {
        if (a.colors == 1)
            finishes.push_back(a);
    }
    std::sort(finishes.begin(), finishes.end(), [](const auto &a, const auto &b) { return a.name < b.name; });
    int index = 0;
    for (const osc::tigerdb::Aspect &a : finishes) {
        choice(list, index++, a.name, a.id == m_filament.tigerAspect, [this, id = a.id] {
            m_filament.tigerAspect = id;
            open(Page::Form);
        });
    }
}

// ---- Update

void Ui::showTigerLoaded()
{
    const TigerView &view = m_hooks.tigerUpdate->view();
    lv_obj_set_hidden(m_loadBar, view.size == 0);
    lv_bar_set_range(m_loadBar, 0, static_cast<std::int32_t>(view.size / 1000));
    lv_bar_set_value(m_loadBar, static_cast<std::int32_t>(view.loaded / 1000), LV_ANIM_OFF);
    const osc::Text text = view.size ? OSC_TR("OsdUi", "%1 of %2 MB")
                                           .arg(megabytes(static_cast<std::uint32_t>(view.loaded)))
                                           .arg(megabytes(static_cast<std::uint32_t>(view.size)))
                                     : OSC_TR("OsdUi", "Looking for an update ...");
    lv_label_set_text(m_loadText, render(text).c_str());
}

void Ui::tigerUpdateScreen()
{
    using State = TigerView::State;
    const TigerView &view = m_hooks.tigerUpdate->view();
    const bool loads = view.state == State::Loading, known = m_hooks.tiger->hasProducts();
    statusBar();
    // Loading goes on without this page
    header(render(OSC_TR("OsdUi", "Products")), [this, loads] {
        if (!loads)
            m_hooks.tigerUpdate->cancel();
        open(m_productsFrom);
    }, "TigerTag");
    lv_obj_t *area = scrollArea(m_screen, 12, 92, 304, 312);
    int y = 0;
    const auto text = [&](const osc::Text &t, std::uint32_t text_color) {
        lv_obj_t *l = label(area, 4, y, 284, render(t), Size::Small, text_color);
        lv_obj_update_layout(l);
        y += lv_obj_get_height(l) + 12;
    };
    if (known) {
        const osc::tigerdb::Tables &card = m_hooks.tiger->card();
        int count = 0;
        for (const osc::tigerdb::BrandFile &file : card.files)
            count += file.products;
        fact(area, &y, render(OSC_TR("OsdUi", "As of")), dateOf(card), color::Text);
        fact(area, &y, render(OSC_TR("OsdUi", "Products")), std::to_string(count), color::Text);
    } else if (!loads) {
        text(OSC_TR("OsdUi", "Load the TigerTag products over Wi-Fi onto the microSD card, or copy the folder data/tigertag of "
                             "OmniSpool into the folder OmniSpool of the card."),
             color::Text);
    }
    if (loads) {
        m_loadBar = lv_bar_create(m_screen);
        styleBar(m_loadBar, 272);
        m_loadText = centered(m_screen, 292, "", Size::Medium, color::Text);
        showTigerLoaded();
        actionButton(0, 1, render(OSC_TR("OsdUi", "Cancel")), color::Raised, [this] { m_hooks.tigerUpdate->cancel(); });
        return;
    }
    if (view.state == State::Failed)
        text(view.message, color::Warning);
    else if (view.state == State::Done)
        text(view.changed ? OSC_TR("OsdUi", "The update worked.") : OSC_TR("OsdUi", "No update needed."), color::GoodLight);
    const osc::Text title = view.state == State::Failed ? OSC_TR("OsdUi", "Try again")
                            : known                     ? OSC_TR("OsdUi", "Update")
                                                        : OSC_TR("OsdUi", "Load");
    actionButton(0, 1, render(title), color::Primary, [this] {
        m_hooks.tigerUpdate->start(m_hooks.wifi && m_hooks.wifi->view().state == WifiView::State::Connected);
    });
}

} // namespace osd::ui
