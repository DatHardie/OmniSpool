#ifndef OSD_UI_H
#define OSD_UI_H

#include "../i18n/OsdTexts.h"
#include "../session/OsdSession.h"

#include <lvgl.h>

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

// Screens of the device, LVGL only
namespace osd::ui {

struct Settings
{
    int firmware = 0;
    std::uint32_t offSeconds = 0; // display timeout, 0: never
    bool canTurnOff = true;       // else no touch could wake it
};

struct Hooks
{
    std::function<long long()> now; // ms, never wraps
    // Store them
    std::function<void(std::uint32_t)> setOffSeconds;
    std::function<void(texts::Language)> setLanguage;
};

class Ui
{
public:
    enum class Page { Start, Tag, Settings, Timeout, Language };

    Ui(Session &session, Settings settings, Hooks hooks);

    void create(lv_obj_t *screen);
    // After lv_timer_handler: taps and changes
    void update();
    void open(Page page);

private:
    using Action = std::function<void()>;
    enum class Tone { Neutral, Good, Warning, Bad };

    void rebuild();
    void updateStep();
    void tapped(lv_obj_t *object, Action action);
    // Parts of the screens
    void statusBar();
    void header(const std::string &title, Action back);
    lv_obj_t *actionButton(int index, int count, const std::string &text, std::uint32_t background, Action action);
    void progress(int y, bool oneLine = false);
    void row(lv_obj_t *list, int index, const std::string &name, const std::string &value, bool more, Action action);
    void choice(lv_obj_t *list, int index, const std::string &name, bool selected, Action action);
    // Screens
    void startScreen();
    void tagCard();
    void tile(int index, const char *icon, const std::string &title, const std::string &status, bool possible,
              Action action);
    void tagScreen();
    void settingsScreen();
    void timeoutScreen();
    void languageScreen();
    void processScreen();
    void questionScreen();
    void emblem(Tone tone, const char *icon, const std::string &title);

    Session &m_session;
    Settings m_settings;
    Hooks m_hooks;
    lv_obj_t *m_screen = nullptr;
    Page m_page = Page::Start;
    std::deque<Action> m_actions; // of the objects shown
    Action m_pending;             // tapped, for update()
    bool m_stale = true;
    unsigned m_revision = 0;
    unsigned m_stepRevision = 0;
    // Updated in place while a step runs
    lv_obj_t *m_step = nullptr;
    lv_obj_t *m_bar = nullptr;
};

} // namespace osd::ui

#endif // OSD_UI_H
