// Test build only, part of OsdDevice.cpp
// !tap X Y | !state | !reader 0|1 | !reply+ PART | !reply REST
// Answers: !ok, !state ..., !more (next part), !error, !request LINE
bool g_pcReader = false; // requests go to the PC
char g_state[240] = "";

// UI task: what the script asks for
void publishState()
{
    const View &v = g_session->view();
    char text[sizeof g_state];
    snprintf(text, sizeof text,
             "tag=%d state=%d code=%s uid=%s content=%d reset=%d done=%d/%d on=%d stack=%u ram=%u block=%u psram=%u",
             static_cast<int>(v.tag), static_cast<int>(v.state), v.code.c_str(), v.card.uid.c_str(),
             static_cast<int>(v.card.content), v.card.canReset, v.done, v.total, panel::isOn(),
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    arbiter([&text](Arbiter &) { memcpy(g_state, text, sizeof g_state); return true; });
}

bool runScript(const char *line, const Stream *port, Stream &pc)
{
    if (port == &screenLink()) {
        if (g_pcReader) {
            pc.print("!request ");
            pc.println(line);
        }
        return g_pcReader;
    }
    if (line[0] != '!')
        return false;
    int x = 0, y = 0;
    if (sscanf(line, "!tap %d %d", &x, &y) == 2) {
        panel::touch(x, y);
        pc.println("!ok");
    } else if (strcmp(line, "!state") == 0) {
        char text[sizeof g_state];
        arbiter([&text](Arbiter &) { memcpy(text, g_state, sizeof text); return true; });
        pc.print("!state ");
        pc.println(text);
    } else if (sscanf(line, "!reader %d", &x) == 1) {
        g_pcReader = x != 0;
        pc.println("!ok");
    } else if (strncmp(line, "!reply+ ", 8) == 0) {
        screenLink().print(line + 8);
        pc.println("!more");
    } else if (strncmp(line, "!reply ", 7) == 0) {
        screenLink().print(line + 7);
        screenLink().print('\n');
        pc.println("!more");
    } else {
        pc.println("!error");
    }
    return true;
}
