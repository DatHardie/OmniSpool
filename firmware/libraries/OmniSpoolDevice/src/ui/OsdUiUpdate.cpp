#include "OsdUi.h"

#include "OsdFormat.h"
#include "OsdWidgets.h"

#include <utility>

// Firmware of the latest release
namespace osd::ui {

namespace {

using State = UpdateView::State;
using texts::render;

std::string version(int number)
{
    return "v" + std::to_string(number);
}

} // namespace

void Ui::showLoaded()
{
    const UpdateView &view = m_hooks.update->view();
    lv_bar_set_range(m_loadBar, 0, static_cast<std::int32_t>(view.size / 1000)); // may come late
    lv_bar_set_value(m_loadBar, static_cast<std::int32_t>(view.loaded / 1000), LV_ANIM_OFF);
    lv_label_set_text(m_loadText, render(OSC_TR("OsdUi", "%1 of %2 MB").arg(megabytes(view.loaded)).arg(megabytes(view.size))).c_str());
}

void Ui::confirmed()
{
    if (m_settings.firmwareNote != FirmwareNote::Checking)
        return;
    m_settings.firmwareNote = FirmwareNote::Worked;
    if (m_page == Page::Firmware)
        m_stale = true;
}

void Ui::leaveFirmware()
{
    m_hooks.update->cancel();
    if (m_hooks.update->view().state != State::Idle)
        return; // installed already
    if (m_settings.firmwareNote != FirmwareNote::Checking)
        m_settings.firmwareNote = FirmwareNote::None; // read
    open(m_setup ? Page::SetupLanguage : Page::Settings);
}

void Ui::lookForUpdate()
{
    m_hooks.update->look(m_hooks.wifi && m_hooks.wifi->view().state == WifiView::State::Connected);
}

void Ui::openFirmware()
{
    open(Page::Firmware);
    // First how the last one went
    if (m_settings.firmwareNote == FirmwareNote::None && m_hooks.update->view().state == State::Idle)
        lookForUpdate();
}

void Ui::firmwareScreen()
{
    const UpdateView &view = m_hooks.update->view();
    const State state = view.state;
    const bool installs = state == State::Loading || state == State::FromPc || state == State::Done;
    const Action leave = [this] { leaveFirmware(); };
    statusBar();
    header("Firmware", installs ? Action() : leave);
    lv_obj_t *area = scrollArea(m_screen, 12, 92, 304, 312);
    int y = 0;
    fact(area, &y, render(OSC_TR("OsdUi", "Installed")), version(m_settings.firmware), color::Text);
    const auto text = [&](const osc::Text &t, std::uint32_t text_color) {
        lv_obj_t *l = label(area, 4, y, 284, render(t), Size::Small, text_color);
        lv_obj_update_layout(l);
        y += lv_obj_get_height(l) + 12;
    };
    const auto bottom = [&](int index, int count, const osc::Text &title, std::uint32_t background, Action action) {
        actionButton(index, count, render(title), background, std::move(action));
    };
    const auto progress = [this] {
        m_loadBar = lv_bar_create(m_screen);
        styleBar(m_loadBar, 232);
        m_loadText = centered(m_screen, 252, "", Size::Medium, color::Text);
        showLoaded();
        centered(m_screen, 292, render(OSC_TR("OsdUi", "Leave the device switched on.")), Size::Small, color::Muted);
    };
    const auto offered = [&](std::uint32_t text_color) {
        fact(area, &y, render(OSC_TR("OsdUi", "Latest release")),
             view.version ? version(view.version) : render(OSC_TR("OsdUi", "version not told")), text_color);
    };
    const Action look = [this] { lookForUpdate(); };
    switch (state) {
    case State::Idle:
        if (m_settings.firmwareNote == FirmwareNote::Checking)
            return text(OSC_TR("OsdUi", "Checking the new version. Leave the device switched on."), color::Text);
        if (m_settings.firmwareNote == FirmwareNote::Worked)
            text(OSC_TR("OsdUi", "The update worked."), color::GoodLight);
        else if (m_settings.firmwareNote == FirmwareNote::WentBack)
            text(OSC_TR("OsdUi", "The new firmware did not finish its first start. The device went back to %1.").arg(version(m_settings.firmware)),
                 color::Warning);
        return bottom(0, 1, osc::Text("", "OK"), color::Primary, leave);
    case State::Looking:
        text(OSC_TR("OsdUi", "Looking for an update ..."), color::Text);
        return bottom(0, 1, OSC_TR("OsdUi", "Cancel"), color::Raised, leave);
    case State::Found:
        if (view.version && view.version <= m_settings.firmware) {
            offered(color::Text);
            text(OSC_TR("OsdUi", "No update needed."), color::GoodLight);
            return bottom(0, 1, OSC_TR("OsdUi", "Look again"), color::Raised, look);
        }
        offered(color::GoodLight);
        text(OSC_TR("OsdUi", "Settings and saved passwords stay."), color::Muted);
        bottom(0, 2, OSC_TR("OsdUi", "Cancel"), color::Raised, leave);
        return bottom(1, 2, OSC_TR("OsdUi", "Install"), color::Primary, [this] { m_hooks.update->install(); });
    case State::Loading:
        offered(color::Text);
        progress();
        return bottom(0, 1, OSC_TR("OsdUi", "Cancel"), color::Raised, leave);
    case State::FromPc:
        text(OSC_TR("OsdUi", "New firmware from the PC"), color::Text);
        return progress();
    case State::Done:
        offered(color::GoodLight);
        return text(OSC_TR("OsdUi", "Installed. The device restarts ..."), color::Text);
    case State::Failed:
        text(view.message, color::Warning);
        return bottom(0, 1, OSC_TR("OsdUi", "Try again"), color::Primary, look);
    }
}

} // namespace osd::ui
