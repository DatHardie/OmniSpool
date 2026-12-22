// Test build only, part of OsdDevice.cpp
// !tap X Y | !drag X FROM TO READS | !state | !reader 0|1 | !reply+ PART | !reply REST
// !sd state | !sd find UID | !sd file UID FROM | !sd remove UID | !sd fault none|card|format|read|full|write
// !net state | !net drop
// Answers: !ok, !state ..., !more (next part), !error, !request LINE
bool g_pcReader = false; // requests go to the PC
char g_state[300] = "";
// Since the last tap or drag
volatile unsigned g_frames = 0, g_frameSum = 0, g_frameMax = 0;

void countFrame(unsigned ms)
{
    if (ms < 3) // nothing drawn
        return;
    g_frames = g_frames + 1;
    g_frameSum = g_frameSum + ms;
    if (ms > g_frameMax)
        g_frameMax = ms;
}

void scriptTouch(int x, int from, int to, int reads)
{
    g_frames = g_frameSum = g_frameMax = 0;
    panel::touch(x, from, to, reads);
}

// UI task: what the script asks for
void publishState()
{
    const View &v = g_session->view();
    char text[sizeof g_state];
    snprintf(text, sizeof text,
             "tag=%d state=%d code=%s uid=%s content=%d reset=%d done=%d/%d on=%d stack=%u ram=%u block=%u psram=%u "
             "page=%d frames=%u avg=%u max=%u",
             static_cast<int>(v.tag), static_cast<int>(v.state), v.code.c_str(), v.card.uid.c_str(),
             static_cast<int>(v.card.content), v.card.canReset, v.done, v.total, panel::isOn(),
             static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)), static_cast<int>(g_ui->page()),
             static_cast<unsigned>(g_frames), static_cast<unsigned>(g_frames ? g_frameSum / g_frames : 0),
             static_cast<unsigned>(g_frameMax));
    arbiter([&text](Arbiter &) { memcpy(g_state, text, sizeof g_state); return true; });
}

// ---- microSD card and Wi-Fi, used by the UI task only
char g_fault[8] = "none";
char g_cardLine[64] = ""; // request, empty: none
char g_cardAnswer[320] = "";
volatile bool g_cardAsked = false;

Storage withFaults(Storage real)
{
    const auto is = [](const char *fault) { return strcmp(g_fault, fault) == 0; };
    Storage s = real;
    s.state = [=] {
        return is("card") ? Storage::State::NoCard : is("format") ? Storage::State::NoFileSystem : real.state();
    };
    s.read = [=](const std::string &path, osc::Bytes *content) {
        return is("read") ? Storage::Read::Failed : real.read(path, content);
    };
    s.write = [=](const std::string &path, const osc::Bytes &content, bool replace) {
        return is("full")    ? Storage::Written::Full
               : is("write") ? Storage::Written::Failed
                             : real.write(path, content, replace);
    };
    return s;
}

void scriptCard()
{
    if (!g_cardAsked)
        return;
    char uid[24] = "";
    unsigned from = 0;
    const long long start = now();
    const Storage card = sdStorage();
    if (strcmp(g_cardLine, "state") == 0) {
        const int state = static_cast<int>(card.state());
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "state=%d ms=%d", state, static_cast<int>(now() - start));
    } else if (sscanf(g_cardLine, "find %20[0-9A-Za-z]", uid) == 1) {
        osc::bambu::Dump dump;
        const int found = static_cast<int>(g_dumps->find(uid, &dump));
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "found=%d ms=%d trailer=%s", found,
                 static_cast<int>(now() - start), dump.isValid() ? dump.blockHex(3).c_str() : "");
    } else if (sscanf(g_cardLine, "file %20[0-9A-Za-z] %u", uid, &from) == 2) {
        osc::Bytes content;
        const bool ok = card.state() == Storage::State::Ready
            && card.read(Dumps::scanPath(uid), &content) == Storage::Read::Ok;
        const std::string part = from < content.size() ? content.substr(from, 200) : std::string();
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "ok=%d size=%u part=%s", ok, static_cast<unsigned>(content.size()),
                 part.c_str());
    } else if (sscanf(g_cardLine, "remove %20[0-9A-Za-z]", uid) == 1) {
        const std::string name = "/sd" + Dumps::scanPath(uid);
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "ok=%d", unlink(name.c_str()) == 0);
    } else if (strcmp(g_cardLine, "net state") == 0) { // no names, no address
        const WifiView &v = g_wifi->view();
        snprintf(g_cardAnswer, sizeof g_cardAnswer,
                 "state=%d error=%d reason=%d stored=%d secret=%d ask=%d address=%d searching=%d waits=%d failed=%d "
                 "found=%u revision=%u",
                 static_cast<int>(v.state), static_cast<int>(v.error), v.reason, v.stored, static_cast<int>(v.secret),
                 v.askKey, !v.address.empty(), v.searching, v.searchWaits, v.searchFailed,
                 static_cast<unsigned>(v.found.size()), g_wifi->revision());
    } else if (strcmp(g_cardLine, "net drop") == 0) {
        wifiRadio().leave();
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "dropped");
    } else if (sscanf(g_cardLine, "fault %7s", g_fault) == 1) {
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "fault=%s", g_fault);
    } else {
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "unknown");
    }
    g_cardAsked = false;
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
    int x = 0, y = 0, to = 0, reads = 0;
    if (sscanf(line, "!tap %d %d", &x, &y) == 2) {
        scriptTouch(x, y, y, 3);
        pc.println("!ok");
    } else if (sscanf(line, "!drag %d %d %d %d", &x, &y, &to, &reads) == 4 && reads > 0) {
        scriptTouch(x, y, to, reads);
        pc.println("!ok");
    } else if (strcmp(line, "!state") == 0) {
        char text[sizeof g_state];
        arbiter([&text](Arbiter &) { memcpy(text, g_state, sizeof text); return true; });
        pc.print("!state ");
        pc.println(text);
    } else if ((strncmp(line, "!sd ", 4) == 0 || strncmp(line, "!net ", 5) == 0)
               && strlen(line + 1) < sizeof g_cardLine && !g_cardAsked) {
        const bool net = line[1] == 'n';
        strcpy(g_cardLine, line + (net ? 1 : 4));
        g_cardAsked = true;
        for (int i = 0; g_cardAsked && i < 3000; ++i)
            delay(5);
        pc.print(net ? "!net " : "!sd ");
        pc.println(g_cardAsked ? "timeout" : g_cardAnswer);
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
