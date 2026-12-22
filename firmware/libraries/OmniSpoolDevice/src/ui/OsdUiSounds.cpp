#include "OsdUi.h"

#include "OsdWidgets.h"

// Tones: one per event and the volume
namespace osd::ui {

namespace {

using texts::render;

const osc::Text &eventName(int event)
{
    static const osc::Text names[SoundSettings::EventCount] = {
        //: tone when a tag is placed
        OSC_TR("OsdUi", "Tag placed"),
        //: tone when reading or writing worked
        OSC_TR("OsdUi", "Success"),
        //: tone when a tag is refused or an error occurs
        OSC_TR("OsdUi", "Refused or error"),
        //: tone when the device asks something
        OSC_TR("OsdUi", "Question"),
    };
    return names[event];
}

std::string percent(int volume)
{
    return std::to_string(volume * 100 / SoundSettings::MaxVolume) + " %";
}

} // namespace

std::string Ui::soundSetting() const
{
    return m_settings.sounds.isSilent() ? render(toneName(0)) : percent(m_settings.sounds.volume);
}

void Ui::soundsScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Tones")), [this] { open(Page::Settings); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    row(list, 0, 56, render(OSC_TR("OsdUi", "Volume")), percent(m_settings.sounds.volume), true, [this] { open(Page::Volume); });
    for (int i = 0; i < SoundSettings::EventCount; ++i) {
        row(list, 56 * (i + 1), 56, render(eventName(i)), render(toneName(m_settings.sounds.tones[static_cast<size_t>(i)])), true, [this, i] {
            m_soundEvent = i;
            m_formY = 0;
            open(Page::Sound);
        });
    }
}

// Tapping also plays it, the page stays
void Ui::soundScreen()
{
    std::uint8_t &tone = m_settings.sounds.tones[static_cast<size_t>(m_soundEvent)];
    statusBar();
    header(render(eventName(m_soundEvent)), [this] { open(Page::Sounds); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    for (int i = 0; i <= static_cast<int>(tones().size()); ++i) {
        choice(list, i, render(toneName(i)), i == tone, [this, i, &tone] {
            tone = static_cast<std::uint8_t>(i);
            soundsChanged(i);
        });
    }
    m_form = list; // keeps its place
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, m_formY, LV_ANIM_OFF);
}

void Ui::volumeScreen()
{
    statusBar();
    header(render(OSC_TR("OsdUi", "Volume")), [this] { open(Page::Sounds); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    for (int i = 1; i <= SoundSettings::MaxVolume; ++i) {
        choice(list, i - 1, percent(i), i == m_settings.sounds.volume, [this, i] {
            m_settings.sounds.volume = static_cast<std::uint8_t>(i);
            // The one for success, else any
            const int tone = m_settings.sounds.tones[SoundSettings::Done];
            soundsChanged(tone ? tone : SoundSettings().tones[SoundSettings::Done]);
        });
    }
}

void Ui::soundsChanged(int tone)
{
    m_hooks.setSounds(m_settings.sounds);
    if (tone)
        m_hooks.play(tone, m_settings.sounds.volume);
    m_stale = true;
}

} // namespace osd::ui
