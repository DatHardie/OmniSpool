// Test build only, part of OsdDevice.cpp
// PC side: tests/device_script.py
// Commands, one per line:
// !tap X Y
// !drag X FROM TO READS
// !state
// !reader 0|1
// !reply+ PART
// !reply REST
// !sd state
// !sd find UID
// !sd file UID FROM
// !sd remove UID
// !sd index
// !sd scans
// !sd view: process, its question or message
// !sd ca NAME
// !sd fault none|card|format|read|full|write
// !sd put NAME HEX: appends
// !sd get NAME FROM
// !sd cut NAME
// !sd names: files in PasswordFiles::Dir
// !sd all DIR: files, and folders with /
// !sd cut /PATH: any other file
// !sd old /PATH: to PATH.old
// !sd pw: state and saved names, no passwords
// !sd pw clear: deletes all tag passwords
// !net state
// !net drop
// !web state
// !web set URL
// !web login USER PASSWORD URL
// !web list 0|1
// !web tag UID
// !web link ID
// !web unlink
// !web yes|no
// !web cancel
// !data state: ms per kind, as in Kinds
// !data dates
// !data start NAME: openspool ... bambu, all
// !data cancel
// !data list NAME [MAKER]: reads this list anew
// !data clear: deletes all data files, see state
// !setup state
// !setup fresh: the next start asks again
// !tiger each BRAND
// !tiger find BRAND ID
// !answer Y [Y2]: taps X 160, 0 none
// Taps once the next PC passwords show
// !away DELAY MS: no tag after DELAY ms
// That lasts MS ms
// !tone state
// !tone T V: tone, volume
// !tone run S V MS: sound, volume
// !ota state
// !ota clear
// !ota add HEX: description
// !ota size N
// !ota fault none|404|503|hop|rel|loop|away|flip|cut|long|stall|slow
// Answers: !ok, !error, !state KEY=VALUE ...
// !more: after !reply+ and !reply
// !sd ...: after !sd commands
// !net ...: after the others from !net on
// Both may be unknown or timeout (15 s)
// !request LINE: any time after !reader 1
bool g_pcReader = false; // requests go to the PC
char g_state[300] = "";
std::uint32_t g_awayFrom = 0, g_awayMs = 0; // reader task only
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
    // Slow with many blocks, would slow downloads
    static std::uint32_t looked = 0;
    static std::size_t stack = 0, block = 0, large = 0;
    if (const std::uint32_t now = millis(); looked == 0 || now - looked > 2000) {
        looked = now;
        stack = uxTaskGetStackHighWaterMark(nullptr);
        block = heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        large = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    }
    snprintf(text, sizeof text,
             "tag=%d state=%d code=%s uid=%s content=%d reset=%d done=%d/%d on=%d stack=%u ram=%u block=%u psram=%u "
             "large=%u page=%d frames=%u avg=%u max=%u",
             static_cast<int>(v.tag), static_cast<int>(v.state), v.code.c_str(), v.card.uid.c_str(),
             static_cast<int>(v.card.content), v.card.canReset, v.done, v.total, panel::isOn(),
             static_cast<unsigned>(stack),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(block),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
             static_cast<unsigned>(large), static_cast<int>(g_ui->page()),
             static_cast<unsigned>(g_frames), static_cast<unsigned>(g_frames ? g_frameSum / g_frames : 0),
             static_cast<unsigned>(g_frameMax));
    arbiter([&text](Arbiter &) { memcpy(g_state, text, sizeof g_state); return true; });
}

// ---- microSD and Wi-Fi: UI task only
char g_fault[8] = "none";
char g_cardLine[512] = ""; // request, empty: none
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
    s.part = [=](const std::string &path, std::size_t at, std::size_t size, osc::Bytes *content) {
        return is("read") ? Storage::Read::Failed : real.part(path, at, size, content);
    };
    s.write = [=](const std::string &path, const osc::Bytes &content, bool replace) {
        return is("full")    ? Storage::Written::Full
               : is("write") ? Storage::Written::Failed
                             : real.write(path, content, replace);
    };
    s.extend = [=](const std::string &path, std::size_t at) {
        return is("full")    ? Storage::Written::Full
               : is("write") ? Storage::Written::Failed
                             : real.extend(path, at);
    };
    s.add = [=](const char *data, std::size_t size) {
        return is("full")    ? Storage::Written::Full
               : is("write") ? Storage::Written::Failed
                             : real.add(data, size);
    };
    return s;
}

// ---- Web server on the device itself, 127.0.0.1:8080
// Image from the unused partition spiffs
char g_otaFault[8] = "none";
osc::Bytes g_otaFile; // description, empty: none
volatile unsigned g_otaSize = 0;

void otaAnswer(int client)
{
    char request[1500] = "";
    for (int got = 0, n = 0; !strstr(request, "\r\n\r\n"); request[got += n] = '\0') {
        n = recv(client, request + got, sizeof request - 1 - got, 0);
        if (n <= 0)
            return;
    }
    const auto is = [](const char *fault) { return strcmp(g_otaFault, fault) == 0; };
    const bool image = strstr(request, ".bin "), hopped = strstr(request, " /hop/");
    const auto header = [client](const char *status, unsigned size, const char *more = "") {
        char text[400];
        const int n = snprintf(text, sizeof text, "HTTP/1.1 %s\r\nContent-Length: %u\r\nConnection: close\r\n%s\r\n", status,
                               size, more);
        send(client, text, n, 0);
    };
    if (is("404") || is("503"))
        return header(g_otaFault, 0);
    if (is("loop") || is("away") || ((is("hop") || is("rel")) && !hopped)) {
        char to[160];
        snprintf(to, sizeof to, "Location: %s/hop/fix%s\r\n",
                 is("rel") ? "" : is("away") ? "http://127.0.0.2:8080" : "http://127.0.0.1:8080", image ? ".bin" : ".json");
        return header("302 Found", 0, to);
    }
    if (!image) {
        if (g_otaFile.empty())
            return header("404 Not Found", 0);
        header("200 OK", g_otaFile.size());
        send(client, g_otaFile.data(), g_otaFile.size(), 0);
        return;
    }
    const esp_partition_t *from = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    const unsigned size = g_otaSize + (is("long") ? 4096 : 0), half = g_otaSize / 2;
    header("200 OK", size);
    static char piece[4096];
    for (unsigned at = 0; at < size;) {
        const unsigned n = std::min<unsigned>(sizeof piece, size - at);
        esp_partition_read_raw(from, at, piece, n);
        if (is("flip") && at <= half && half < at + n)
            piece[half - at] ^= 1;
        if (is("cut") && at >= half)
            return;
        if (is("stall") && at >= half)
            return vTaskDelay(pdMS_TO_TICKS(20000));
        if (is("slow"))
            vTaskDelay(pdMS_TO_TICKS(50));
        for (unsigned sent = 0; sent < n;) {
            const int k = send(client, piece + sent, n - sent, 0);
            if (k <= 0)
                return;
            sent += k;
        }
        at += n;
    }
}

void otaServer(void *)
{
    const int server = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(8080);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(server, reinterpret_cast<sockaddr *>(&address), sizeof address);
    listen(server, 2);
    for (;;) {
        const int client = accept(server, nullptr, nullptr);
        if (client < 0) {
            vTaskDelay(100);
            continue;
        }
        otaAnswer(client);
        close(client);
    }
}

void scriptOta(const char *line, char *answer, std::size_t size)
{
    static bool runs = false; // needs the network started
    if (!runs)
        runs = xTaskCreatePinnedToCore(otaServer, "webserver", 8192, nullptr, 1, nullptr, 0) == pdPASS;
    char hex[440] = "";
    unsigned value = 0;
    if (strcmp(line, "clear") == 0)
        g_otaFile.clear();
    else if (sscanf(line, "add %439s", hex) == 1) {
        osc::Bytes bytes;
        osc::fromHex(hex, &bytes);
        g_otaFile += bytes;
    } else if (sscanf(line, "size %u", &value) == 1)
        g_otaSize = value;
    else if (sscanf(line, "fault %7s", g_otaFault) != 1 && strcmp(line, "state") != 0) {
        snprintf(answer, size, "unknown");
        return;
    }
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    esp_ota_get_state_partition(running, &state);
    const UpdateView v = g_update->view();
    snprintf(answer, size, "state=%d version=%d size=%u loaded=%u file=%u running=%s image=%x note=%d up=%u stack=%u ramlow=%u text=%.90s",
             static_cast<int>(v.state), v.version, static_cast<unsigned>(v.size),
             static_cast<unsigned>(v.loaded), static_cast<unsigned>(g_otaFile.size()), running->label,
             static_cast<unsigned>(state), static_cast<int>(updateNote()), static_cast<unsigned>(now() / 1000), updateStackLeft(),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)), v.message.render().c_str());
}

int g_transferTaps[2] = {}; // Y, 0: none

void answerTransfer()
{
    static unsigned revision = 0;
    static long long shownMs = 0;
    if (g_transfer->revision() != revision) {
        revision = g_transfer->revision();
        shownMs = g_transfer->asks() != Transfer::Asks::Nothing ? now() : 0;
    }
    if (!shownMs || now() - shownMs < 2000)
        return;
    shownMs = 0;
    if (g_transferTaps[0])
        scriptTouch(160, g_transferTaps[0], g_transferTaps[0], 3);
    g_transferTaps[0] = g_transferTaps[1];
    g_transferTaps[1] = 0;
}

// ---- Tag type data: UI task only
unsigned g_loadMs[DataKinds] = {}; // from the internet or the PC

void timeLoads()
{
    static bool ran = false;
    static DataKind kind = DataKind::OpenSpool;
    static long long since = 0;
    const DataView &v = g_databases->view();
    const bool pc = v.state == DataView::State::FromPc, runs = pc || v.state == DataView::State::Loading;
    if (runs && !ran)
        std::fill(std::begin(g_loadMs), std::end(g_loadMs), 0);
    if (runs && (!ran || v.progress.kind != kind)) {
        kind = v.progress.kind;
        since = now();
    }
    if (runs && (!pc || g_dataInbox->progress().runs))
        g_loadMs[static_cast<int>(kind)] = static_cast<unsigned>(now() - since);
    ran = runs;
}

std::atomic<unsigned> g_cleared{0}, g_clearMs{0};
std::atomic<bool> g_clearing{false}, g_clearEnded{false};

// Exactly the data places, never own scans
// Own task: slow, FAT searches for each
void runClearing(void *)
{
    const long long start = now();
    for (const DataKind kind : osc::database::Kinds) {
        // The index first: never without data
        for (const std::string &file : {osc::originals::indexName(kind), osc::originals::dataName(kind)}) {
            for (const char *end : {"", ".old", ".new"})
                g_cleared += g_storage.remove(dataPath(file) + end);
        }
    }
    g_clearMs = static_cast<unsigned>(now() - start);
    g_clearEnded = true;
    vTaskDelete(nullptr);
}

bool startClearing()
{
    if (g_storage.state() != Storage::State::Ready || !g_dataClaim.take())
        return false;
    g_cleared = g_clearMs = 0;
    g_clearing = xTaskCreatePinnedToCore(runClearing, "clear", 6144, nullptr, 1, nullptr, 0) == pdPASS;
    if (!g_clearing)
        g_dataClaim.free();
    return g_clearing;
}

void lookAfterClearing()
{
    if (!g_clearEnded.exchange(false))
        return;
    g_clearing = false;
    g_dataClaim.free();
    g_lists->changed();
    g_databases->look();
}

void scriptSetup(const char *what, char *answer, std::size_t size)
{
    const char *const keys[] = {PrefSetup, PrefLanguage, PrefHidden, PrefOffSeconds, PrefMakers, PrefSounds,
                                PrefBrightness, PrefSpoolOrder};
    Preferences prefs;
    if (!prefs.begin(Prefs, false)) {
        snprintf(answer, size, "unknown");
        return;
    }
    if (strcmp(what, "fresh") == 0) {
        for (const char *key : keys)
            prefs.remove(key);
    }
    int stored = 0;
    for (const char *key : keys)
        stored += prefs.isKey(key);
    prefs.end();
    snprintf(answer, size, "stored=%d open=%d used=%u", stored, g_setup, g_usedKinds.load());
}

void scriptData(const char *what, char *answer, std::size_t size)
{
    char name[16] = "";
    DataKind kind = DataKind::OpenSpool;
    if (strcmp(what, "dates") == 0) {
        g_databases->look();
        int at = 0;
        for (const DataKind k : osc::database::Kinds) {
            const Databases::Entry &e = g_databases->entry(k);
            at += snprintf(answer + at, size - at, "%s%s=%s%s", at ? " " : "", osc::database::name(k), e.date.c_str(),
                           e.builtIn ? "*" : e.isComplete ? "" : "?");
        }
        return;
    }
    char maker[64] = "";
    if (sscanf(what, "list %15s %63[^\n]", name, maker) >= 1 && osc::database::kindFrom(name, &kind)) {
        const unsigned before = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
        const long long start = now();
        long long slowest = 0;
        g_lists->changed();
        for (bool ready = g_lists->prepare(kind, maker); !ready; ready = g_lists->isReady()) {
            const long long piece = now();
            g_lists->tick();
            slowest = std::max(slowest, now() - piece);
            vTaskDelay(1);
        }
        const filaments::Table &t = g_lists->table(kind);
        snprintf(answer, size, "ms=%d slowest=%d makers=%u materials=%u colors=%u values=%u builtin=%d psram=%d",
                 static_cast<int>(now() - start), static_cast<int>(slowest), t.makerCount, t.materialCount, t.colorCount, t.valueCount,
                 &t == &filaments::shipped(), static_cast<int>(before - heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
        return;
    }
    bool ok = true;
    if (sscanf(what, "start %15s", name) == 1) {
        std::vector<DataKind> kinds;
        if (strcmp(name, "all") == 0)
            kinds.assign(std::begin(osc::database::Kinds), std::end(osc::database::Kinds));
        else if (osc::database::kindFrom(name, &kind))
            kinds.push_back(kind);
        ok = !kinds.empty();
        if (ok)
            g_databases->start(std::move(kinds), g_wifi->view().state == WifiView::State::Connected);
    } else if (strcmp(what, "cancel") == 0) {
        g_databases->cancel();
    } else if (strcmp(what, "clear") == 0) {
        ok = startClearing();
    } else {
        ok = strcmp(what, "state") == 0;
    }
    const DataView &v = g_databases->view();
    std::string text;
    for (const DataReply::Failed &f : v.failed) {
        for (const DataKind k : f.kinds)
            text += std::string(osc::database::name(k)) + ' ';
        text += f.error.render() + ' ';
    }
    snprintf(answer, size,
             "ok=%d state=%d kind=%s loaded=%u size=%u left=%.20s changed=%d busy=%d ms=%u/%u/%u/%u clearing=%d cleared=%u/%u "
             "stack=%u ramlow=%u psram=%u text=%.80s",
             ok, static_cast<int>(v.state), osc::database::name(v.progress.kind), static_cast<unsigned>(v.progress.done),
             static_cast<unsigned>(v.progress.total), v.left.isEmpty() ? "-" : v.left.render().c_str(), v.changed, g_databases->busy(),
             g_loadMs[0], g_loadMs[1], g_loadMs[2], g_loadMs[3], g_clearing.load(), g_cleared.load(), g_clearMs.load(),
             dataStackLeft(),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)), text.c_str());
}

void scriptCard()
{
    if (!g_cardAsked)
        return;
    char uid[24] = "", file[64] = "", hex[440] = "";
    unsigned from = 0;
    const long long start = now();
    const Storage card = sdStorage();
    int tone = 0, volume = 0, ms = 0;
    if (strncmp(g_cardLine, "tone ", 5) == 0) {
        if (sscanf(g_cardLine + 5, "%d %d", &tone, &volume) == 2)
            audio::play(tone, volume);
        else if (sscanf(g_cardLine + 5, "run %d %d %d", &tone, &volume, &ms) == 3)
            audio::run(tone, volume, ms);
        const audio::State s = audio::state();
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "played=%u failed=%u stack=%u last=%d running=%d blocks=%u slowest=%u",
                 s.played, s.failed, s.stack, s.last, s.running, s.blocks, s.slowest);
    } else if (strncmp(g_cardLine, "ota ", 4) == 0) {
        scriptOta(g_cardLine + 4, g_cardAnswer, sizeof g_cardAnswer);
    } else if (strcmp(g_cardLine, "state") == 0) {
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
    } else if (strcmp(g_cardLine, "index") == 0) {
        const unsigned before = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
        const std::unique_ptr<Collection> all = g_dumps->collection();
        long long slowest = 0;
        for (long long piece = start; all->step() == Collection::State::Reading; piece = now()) {
            slowest = std::max(slowest, now() - piece);
            vTaskDelay(1);
        }
        unsigned materials = 0, types = 0, colors = 0, uids = 0;
        if (all->isRead()) {
            materials = static_cast<unsigned>(all->tree().materials().size());
            types = static_cast<unsigned>(all->tree().types().size());
            colors = static_cast<unsigned>(all->tree().colors().size());
            uids = static_cast<unsigned>(all->tree().count());
        }
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "read=%d ms=%d slowest=%d materials=%u types=%u colors=%u uids=%u psram=%u",
                 static_cast<int>(all->step()), static_cast<int>(now() - start), static_cast<int>(slowest), materials, types, colors,
                 uids, before - static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    } else if (strcmp(g_cardLine, "scans") == 0) {
        std::vector<std::string> uids;
        const int read = static_cast<int>(g_dumps->scans(&uids));
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "read=%d ms=%d uids=%u first=%s", read,
                 static_cast<int>(now() - start), static_cast<unsigned>(uids.size()),
                 uids.empty() ? "" : uids.front().c_str());
    } else if (sscanf(g_cardLine, "ca %15[a-z]", uid) == 1) { // from ca-NAME.pem, any size
        const std::string to = std::string("/sd") + Spoolman::CaPath;
        unlink(to.c_str());
        FILE *in = card.state() == Storage::State::Ready ? fopen(("/sd/OmniSpool/ca-" + std::string(uid) + ".pem").c_str(), "r")
                                                         : nullptr;
        FILE *out = in ? fopen(to.c_str(), "w") : nullptr;
        unsigned size = 0;
        for (int c = 0; out && (c = fgetc(in)) != EOF; ++size)
            fputc(c, out);
        if (in)
            fclose(in);
        if (out)
            fclose(out);
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "ok=%d size=%u", out != nullptr, size);
    } else if (sscanf(g_cardLine, "put %63s %439s", file, hex) == 2) {
        osc::Bytes bytes;
        mkdir((std::string("/sd") + PasswordFiles::Dir).c_str(), 0777);
        FILE *out = osc::fromHex(hex, &bytes) ? fopen((std::string("/sd") + PasswordFiles::Dir + '/' + file).c_str(), "a") : nullptr;
        const bool ok = out && fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size();
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "ok=%d", out && fclose(out) == 0 && ok);
    } else if (sscanf(g_cardLine, "get %63s %u", file, &from) == 2) {
        osc::Bytes content;
        card.pieces(std::string(PasswordFiles::Dir) + '/' + file, [&content](const char *data, std::size_t size) {
            content.append(data, size);
            return true;
        });
        const std::string part = from < content.size() ? content.substr(from, 200) : std::string();
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "size=%u part=%s", static_cast<unsigned>(content.size()), part.c_str());
    } else if (sscanf(g_cardLine, "old %63s", file) == 1) { // as if power was lost
        const std::string from = "/sd" + std::string(file);
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "ok=%d", rename(from.c_str(), (from + ".old").c_str()) == 0);
    } else if (sscanf(g_cardLine, "cut %63s", file) == 1) {
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "ok=%d", card.remove(file[0] == '/' ? file : std::string(PasswordFiles::Dir) + '/' + file));
    } else if (sscanf(g_cardLine, "all %63s", file) == 1) {
        std::string all;
        unsigned count = 0;
        if (DIR *folder = card.state() == Storage::State::Ready ? opendir(("/sd" + std::string(file)).c_str()) : nullptr) {
            for (; const dirent *entry = readdir(folder); ++count)
                all += (all.empty() ? "" : "|") + std::string(entry->d_name) + (entry->d_type == DT_DIR ? "/" : "");
            closedir(folder);
        }
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "count=%u names=%s", count, all.c_str());
    } else if (strcmp(g_cardLine, "names") == 0) {
        std::vector<std::string> names;
        const osc::Text problem = g_passwordFiles->list(&names);
        std::string all;
        for (const std::string &name : names)
            all += name + ' ';
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "count=%u %.200s %.60s", static_cast<unsigned>(names.size()), all.c_str(),
                 problem.render().c_str());
    } else if (strcmp(g_cardLine, "view") == 0) {
        const View &v = g_session->view();
        std::string text = (v.state == View::State::Ask ? v.question.text
                            : v.reasons.empty()         ? v.message
                                                        : v.reasons.back()).render();
        for (char &c : text)
            c = c == '\n' ? ' ' : c;
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "state=%d ask=%s open=%d text=%.250s", static_cast<int>(v.state),
                 v.question.id.c_str(), g_passwords->isOpen(), text.c_str());
    } else if (strcmp(g_cardLine, "pw clear") == 0) {
        g_passwords->eraseAll();
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "ok");
    } else if (strcmp(g_cardLine, "pw") == 0) {
        const PasswordFilesView &v = g_passwordFiles->view();
        const bool working = v.state == PasswordFilesView::State::Working;
        const int opened = working ? -1 : static_cast<int>(g_passwords->open());
        int links = 0, backedUp = 0;
        for (const Passwords::Entry &e : g_passwords->entries()) {
            links += g_passwords->tags(e.password.name);
            backedUp += e.backedUp;
        }
        snprintf(g_cardAnswer, sizeof g_cardAnswer,
                 "state=%d exporting=%d wrong=%d file=%s stored=%d opened=%d count=%u links=%d backedup=%d ms=%d text=%.120s",
                 static_cast<int>(v.state), v.exporting, v.wrongPassphrase, v.file.c_str(), g_passwords->stored(), opened,
                 static_cast<unsigned>(g_passwords->entries().size()), links, backedUp, static_cast<int>(now() - start),
                 v.message.render().c_str());
        if (!working)
            g_passwords->close();
    } else if (strcmp(g_cardLine, "net state") == 0) { // no names, no address
        const WifiView &v = g_wifi->view();
        snprintf(g_cardAnswer, sizeof g_cardAnswer,
                 "state=%d error=%d stored=%d secret=%d ask=%d address=%d searching=%d waits=%d failed=%d "
                 "found=%u revision=%u",
                 static_cast<int>(v.state), static_cast<int>(v.error), v.stored, static_cast<int>(v.secret),
                 v.askKey, !v.address.empty(), v.searching, v.searchWaits, v.searchFailed,
                 static_cast<unsigned>(v.found.size()), g_wifi->revision());
    } else if (strcmp(g_cardLine, "net drop") == 0) {
        wifiRadio().leave();
        snprintf(g_cardAnswer, sizeof g_cardAnswer, "dropped");
    } else if (strncmp(g_cardLine, "web ", 4) == 0) {
        const char *what = g_cardLine + 4;
        int number = 0;
        char user[16] = "", password[16] = "", url[48] = "";
        if (sscanf(what, "login %15s %15s %47s", user, password, url) == 3)
            g_spoolman->setUp(url, user, std::string(password));
        else if (strncmp(what, "set ", 4) == 0)
            g_spoolman->setUp(what + 4, "", {});
        else if (sscanf(what, "list %d", &number) == 1)
            g_spoolman->load(number != 0);
        else if (sscanf(what, "link %d", &number) == 1)
            g_spoolman->link(number);
        else if (sscanf(what, "tag %15s", user) == 1) // not on Start or its own pages
            g_spoolman->setTag(user);
        else if (strcmp(what, "unlink") == 0)
            g_spoolman->unlink();
        else if (strcmp(what, "yes") == 0 || strcmp(what, "no") == 0)
            g_spoolman->answer(what[0] == 'y');
        else if (strcmp(what, "cancel") == 0)
            g_spoolman->cancel();
        const SpoolmanView &v = g_spoolman->view(); // no address, no user
        snprintf(g_cardAnswer, sizeof g_cardAnswer,
                 "state=%d action=%d code=%s key=%d stored=%d listed=%d spools=%u order=%s owner=%d spool=%d "
                 "filament=%d stack=%u ramlow=%u psram=%u text=%.90s",
                 static_cast<int>(v.state), static_cast<int>(v.action), v.code.c_str(), v.askKey,
                 v.stored, v.listed, static_cast<unsigned>(v.spools.size()),
                 osc::spoolman::orderId(g_spoolman->order()), v.ownerKnown, v.spool ? v.spool->id : 0,
                 v.filament ? v.filament->id : 0, httpStackLeft(),
                 static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
                 static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)), v.message.render().c_str());
    } else if (strncmp(g_cardLine, "data ", 5) == 0) {
        scriptData(g_cardLine + 5, g_cardAnswer, sizeof g_cardAnswer);
    } else if (strncmp(g_cardLine, "setup ", 6) == 0) {
        scriptSetup(g_cardLine + 6, g_cardAnswer, sizeof g_cardAnswer);
    } else if (strncmp(g_cardLine, "tiger ", 6) == 0) {
        unsigned brand = 0, id = 0, count = 0;
        osc::tigerdb::Product product;
        if (sscanf(g_cardLine + 6, "find %u %u", &brand, &id) == 2) {
            const bool found = g_tiger->find(static_cast<std::uint16_t>(brand), id, &product);
            snprintf(g_cardAnswer, sizeof g_cardAnswer, "found=%d ms=%d name=%s", found, static_cast<int>(now() - start),
                     product.name.c_str());
        } else if (sscanf(g_cardLine + 6, "each %u", &brand) == 1) {
            const bool read = g_tiger->each(static_cast<std::uint16_t>(brand), [&](const osc::tigerdb::Product &) { return ++count > 0; });
            snprintf(g_cardAnswer, sizeof g_cardAnswer, "read=%d ms=%d count=%u", read, static_cast<int>(now() - start), count);
        } else {
            snprintf(g_cardAnswer, sizeof g_cardAnswer, "unknown");
        }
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
    } else if (sscanf(line, "!answer %d %d", &x, &y) >= 1) {
        g_transferTaps[0] = x;
        g_transferTaps[1] = y;
        pc.println("!ok");
    } else if (sscanf(line, "!away %d %d", &x, &y) == 2) {
        g_awayFrom = millis() + x;
        g_awayMs = y;
        pc.println("!ok");
    } else if (strcmp(line, "!state") == 0) {
        char text[sizeof g_state];
        arbiter([&text](Arbiter &) { memcpy(text, g_state, sizeof text); return true; });
        pc.print("!state ");
        pc.println(text);
    } else if ((strncmp(line, "!sd ", 4) == 0 || strncmp(line, "!net ", 5) == 0
                || strncmp(line, "!web ", 5) == 0 || strncmp(line, "!ota ", 5) == 0 || strncmp(line, "!data ", 6) == 0
                || strncmp(line, "!setup ", 7) == 0
                || strncmp(line, "!tiger ", 7) == 0
                || strncmp(line, "!tone ", 6) == 0)
               && strlen(line + 1) < sizeof g_cardLine && !g_cardAsked) {
        const bool sd = strncmp(line, "!sd ", 4) == 0;
        strcpy(g_cardLine, line + (sd ? 4 : 1));
        g_cardAsked = true;
        for (int i = 0; g_cardAsked && i < 3000; ++i)
            delay(5);
        pc.print(sd ? "!sd " : "!net ");
        pc.println(g_cardAsked ? "timeout" : g_cardAnswer);
    } else if (sscanf(line, "!reader %d", &x) == 1) {
        g_pcReader = x != 0;
        screenLink().print('\n'); // ends a reply cut short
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
