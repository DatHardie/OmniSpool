#include "OsdUi.h"

#include "OsdWidgets.h"

// Tones: one per event and the volume
namespace osd::ui {

namespace {

using texts::render;

constexpr int RunningRow = SoundSettings::EventCount;

const osc::Text &eventName(int event)
{
    static const osc::Text names[RunningRow + 1] = {
        //: tone when a tag is placed
        OSC_TR("OsdUi", "Tag placed"),
        //: tone when reading or writing worked
        OSC_TR("OsdUi", "Success"),
        //: tone when a tag is refused or an error occurs
        OSC_TR("OsdUi", "Refused or error"),
        //: tone when the device asks something
        OSC_TR("OsdUi", "Question"),
        //: tone when the tag slips away while reading or writing
        OSC_TR("OsdUi", "Contact lost"),
        //: sound while reading or writing
        OSC_TR("OsdUi", "In progress"),
    };
    return names[event];
}

std::string percent(int volume)
{
    return volume == 0 ? render(toneName(0)) : std::to_string(volume * 100 / SoundSettings::MaxVolume) + " %";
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
    int y = 56;
    for (const int i : {int(SoundSettings::Placed), RunningRow, int(SoundSettings::Lost), int(SoundSettings::Done), int(SoundSettings::Failed), int(SoundSettings::Question)}) {
        const osc::Text name = i == RunningRow ? runningName(m_settings.sounds.running)
                                               : toneName(m_settings.sounds.tones[static_cast<size_t>(i)]);
        row(list, y, 56, render(eventName(i)), render(name), true, [this, i] {
            m_soundEvent = i;
            m_formY = 0;
            open(Page::Sound);
        });
        y += 56;
    }
}

// Tapping also plays it, the page stays
void Ui::soundScreen()
{
    const bool running = m_soundEvent == RunningRow;
    std::uint8_t &tone = running ? m_settings.sounds.running : m_settings.sounds.tones[static_cast<size_t>(m_soundEvent)];
    statusBar();
    header(render(eventName(m_soundEvent)), [this] { open(Page::Sounds); });
    lv_obj_t *list = scrollArea(m_screen, 12, 92, 304, 380);
    for (int i = 0; i <= static_cast<int>(running ? runningSounds().size() : tones().size()); ++i) {
        choice(list, i, render(running ? runningName(i) : toneName(i)), i == tone, [this, i, running, &tone] {
            tone = static_cast<std::uint8_t>(i);
            soundsChanged();
            if (running)
                m_hooks.tryRunning(m_settings.sounds.volume ? i : 0, m_settings.sounds.volume);
            else if (i && m_settings.sounds.volume)
                m_hooks.play(i, m_settings.sounds.volume);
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
    for (int i = 0; i <= SoundSettings::MaxVolume; ++i) {
        choice(list, i, percent(i), i == m_settings.sounds.volume, [this, i] {
            m_settings.sounds.volume = static_cast<std::uint8_t>(i);
            // The one for success, else any
            const int tone = m_settings.sounds.tones[SoundSettings::Done];
            soundsChanged();
            if (i)
                m_hooks.play(tone ? tone : SoundSettings().tones[SoundSettings::Done], m_settings.sounds.volume);
        });
    }
}

void Ui::soundsChanged()
{
    m_hooks.setSounds(m_settings.sounds);
    m_stale = true;
}

} // namespace osd::ui
